# GROVA Cube API

## Optional Founder status compression

On Founder .292 both status aliases accept `?compression=deflate` with a
single `Accept-Encoding: deflate` token. A successful encoded response carries
`Content-Encoding: deflate` and the wire length. Decompress its zlib stream
before parsing the usual JSON document. Other requests receive ordinary JSON.
CPU, size or external-memory limits can also yield ordinary JSON. A comparison
client should verify the response header on each read. The recorded status
build time includes encoding and the status byte counter measures the wire body.
On .294 each negotiated HTTP 200 additionally returns
`X-GROVA-Status-Encoding` (compressed, input_limit, workspace_unavailable,
buffer_unavailable, codec_error, deadline or wire_limit) and
`X-GROVA-Encode-Us`. Both describe this response, including identity fallback.

On .312 the Founder dashboard requests compression for its regular status poll.
The controller also accepts an unweighted list of encodings containing the
case-insensitive token `deflate`, including ordinary browser offers such as
`gzip, deflate, br`. Weighted offers keep the identity response. The explicit
query remains required. Encoder resource and time limits still apply.


## Current Founder ESP32-S3 API

This section covers `grova_founder_s3`. The later operation examples describe
the legacy V1 firmware.

The two status routes return the same v1 contract. From Founder .266,
`api_version` is the integer 1. Older Founder builds omit it. The public
status fields include `cube_id`, `boot_session_id`, `firmware_version`,
`hardware_profile`, `uptime_s`, `equipment_revision`, `rest_mode.enabled`,
`time_synced` and the arrays `devices`, `equipment`, `outputs`, `fan_ports`
and `event_log.events`. Timing counters may advance between reads.

| Method and route | Purpose |
| --- | --- |
| `GET /` | Founder dashboard on the station or direct interface and Wi-Fi setup on the provisioning interface. |
| `GET /wifi` | Wi-Fi setup page. |
| `GET /api/v1/ota/progress` | Open a single read-only OTA progress stream before transfer. Requires the current `X-GROVA-Core` header. |
| `GET /api/v1/status`, `GET /api/status` | System health, time, signals and sources, devices, outputs, automation and recent events. The second route is an alias. |
| `GET /api/v1/signals` | Physical inventory and compact named virtual measurements. |
| `GET /api/v1/events` | Bounded event log. |
| `GET /api/v1/history` | Bounded RAM history with null gaps for missing readings. |
| `GET /api/v1/history/daily`, `GET /api/v1/history/weekly`, `GET /api/v1/history/monthly` | Aggregate catalogs and per-series history. |
| `GET /api/v1/history/summary` | Statistics for a selected series and recent window. |
| `GET /api/v1/history/system` | [System monitor log](system-monitor.md) for this boot and most recent incident. No sensor selection. |
| `POST /api/v1/history/pid` | Simulate a bounded PID policy over one measured series. No actuator binding or saved setting. |
| `POST /api/v1/history/climate-score` | Read-only weighted time-in-range score for selected climate series. |
| `POST /api/v1/history/recipe` | Evaluate a schema-1 typed expression over the retained RAM history. |
| `GET /api/v1/configuration` | Credential-free equipment backup. |
| `POST /api/v1/configuration/restore/preview` | Validate an equipment, named-sensor or shared dashboard backup against the current controller configuration. |
| `POST /api/v1/sensors/redundancy/preview` | Evaluate an ordered sensor list, minimum quorum and maximum disagreement against current physical samples. |
| `GET /api/v1/sensors/descriptors` | Read cached manufacturer serials and replacement counts for ready SHT4x and SCD4x devices on their exact source IDs. Reference readings include SHT4x temperature/humidity and, on .315, SCD4x CO₂ with quality, raw value, sample time and age. |
| `GET /api/v1/diagnostics/memory` | Byte-addressable internal and external RAM. Each region reports total free bytes, largest single block and free block count. |
| `GET /api/v1/dashboard/layout` | Read the optional shared dashboard layout. |
| `GET /api/v1/virtual-sensors/configuration` | Separate virtual-sensor backup. |
| `GET /api/v1/automation/preview` | Evaluate a saved automatic slot. |
| `POST /api/v1/automation/preview` | Evaluate an unsaved configuration draft. |
| `GET /api/v1/profiles/catalog` | Read the examples bundled with this Founder build. |
| `POST /api/v1/profiles/bindings/preview` | List options for binding portable roles. |
| `POST /api/v1/profiles/import/preview` | Validate role selections and produce an equipment draft. |
| `GET /api/v1/wifi`, `POST /api/v1/wifi`, `GET /api/v1/wifi/scan`, `POST /api/v1/wifi/scan` | Provisioning status, connection trial and scan. See the [setup contract](wifi-setup.md). |
| `POST /api/v1/wifi/direct` | Complete first-time setup in the paused direct access point mode. |
| `POST /api/v1/wifi/address` | Test a station IPv4 address, confirm it from the new address or return to DHCP in Pause. |
| `POST /api/v1/control` | JSON application commands for operation, assignments and settings. |

CI compares the method and path entries in this table with the explicit route
registrations in the Founder web application and shared Wi-Fi module. Update the
table when a registration changes. The setup fallback for unmatched GET requests
is handled separately by the server.

### Paired lab profile

The separate [paired profile](founder-access.md#paired-lab-profile)
requires a USB-issued HTTP Basic credential on all routes, including
setup. Missing or invalid credentials produce 401 `ACCESS_REQUIRED`.
Insufficient permissions produce 403 `ACCESS_ROLE`. Both status
aliases return `X-GROVA-Role` on success. Its values are `viewer`,
`operator` and `admin`. The dashboard uses the header for feedback.
The Core authorizes every request and decoded operation. Use
`https://` on port 443 and the [verified board certificate](founder-https.md)
for every route on the isolated bench. A supplied browser origin must use
HTTPS and match the request authority. Port 80 stays closed in this profile.

In this profile, the administrator's `GET /api/v1/diagnostics/memory`
response remains version 1 and adds an `https` object. The response is
bounded to 1024 bytes. Regular builds retain the 512-byte limit and omit
this object.

- `cube_id` and `boot_session_id` identify the scope of the measurements.
- `active` counts established sessions including this request and ongoing
  dashboard transfers. `max_active` is the peak since boot, at most two.
- `established`, `setup_errors`, `failed` and `timeouts` count successful
  negotiations, setup errors, failed negotiations and expired negotiations.
  TCP sockets that never send data count as idle HTTP input.
- `max_handshake_ms` is the longest observed negotiation from first data
  to completion, including unsuccessful attempts. The four-second deadline
  starts at TCP acceptance. `min_worker_stack_bytes` is the smallest observed
  remaining worker stack on the ESP32, or `null` without a measurement.

See [the two-session procedure](founder-https.md#measure-two-concurrent-sessions)
for the sampling order and limits of the observations.

### Restore preview storage evidence

From Founder .552 an equipment preview that cannot resolve a named rule
input can include `missing_virtual_reference` in its HTTP 400 response.
The object has the exact `source`, the rule's `signal` and a `kind` of
`sensor` (source absent) or `signal` (source present without that quantity).
An absent source takes priority across rules. The object is omitted for
an unverified sensor registry, a revision conflict and successful previews.
The existing error code and message remain available to older clients.

From Founder .471, a valid restore preview includes `nvs.record_bytes`
for the proposed record with its storage header, `minimum_entries` and
the current `free_entries` (null on SDK error). The lower bound is two
entries for one blob index and one chunk header plus one per 32 payload
bytes, rounded up. Additional chunks, fragmentation and other settings
can still prevent a write. See the
[ESP-IDF page layout](https://docs.espressif.com/projects/esp-idf/en/v4.4.8/esp32s3/api-reference/storage/nvs_flash.html#structure-of-a-page).
The response's `valid` flag grades configuration compatibility.
`preview_configuration.py --restore-plan` blocks staging the next
changed scope on insufficient or unknown reported space. Older previews
without the object provide no space check. Repeat after each change.

From .479, an equipment preview that would initialize the first
pump budget also reports `initial_budget_entries: 6`. These entries
are included in `minimum_entries`. The budget (32 bytes) and presence
marker (8 bytes) are two separate blobs with their own overhead.
Existing budgets need neither extra write during configuration.

The controller repeats the space check before requesting Pause for
equipment and virtual sensor restore, and before saving a dashboard
layout. A shortfall or unavailable count returns `RESTORE_SPACE`.
The dashboard reset still uses the ordinary verified write. Immediately
before creating a first budget, the equipment writer checks the combined
minimum again, including on ordinary configuration saves.

### Request handling

Founder .428 reads GET and POST requests incrementally, with one request
per connection. The server accepts HTTP/1.0 or HTTP/1.1 with a local
path. HTTP/1.1 requires Host. Each of two sockets has five seconds
from acceptance to complete the request, including idle time. The loop
makes at most one nonblocking receive of up to 1,024 bytes across both
sockets per pass. A disconnected or expired request loses its partial
data without dispatch. Recheck controller state before retrying a write.

The request line and headers together may occupy 4,096 bytes with CRLF
line endings. Up to 40 unique header names and 16 arguments are allowed,
including the JSON body as one argument. Use a single decimal
`Content-Length` for bodies up to 16 KiB. Individual route limits
can be lower. GET bodies, transfer coding, repeated headers and empty
browser-origin headers are rejected. Expect handshakes are unsupported.
Wi-Fi credential submission uses a URL-encoded form of at most 512 bytes
with unique `ssid` and `password` fields in the body only. From .478
the 202 response includes a volatile `attempt` for comparison with
[setup status](wifi-setup.md#confirming-a-network-change). A matching
network name alone cannot confirm a password change.

The nine operational JSON POST routes (control, three history operations
and five previews) check browser headers before the application copies
the body. A nonempty `Origin` must match the HTTP authority, allowing
hostname case differences and the default port 80. From .381 a nonempty
`Sec-Fetch-Site` must independently be `same-origin`. A mismatch returns
403 with `REQUEST_ORIGIN`. Native clients may omit both. These checks do
not identify or authenticate an operator. From .426 the same origin checks apply before
authorizing Wi-Fi credential submission, direct commissioning and both
scan methods. The setup key and AP request header rules still apply.

From .441 the dashboard and Wi-Fi setup pages send
`Content-Security-Policy: frame-ancestors 'self'` and
`X-Frame-Options: SAMEORIGIN`. Use a top-level link from another origin,
including a home automation dashboard on a different port. A frame
served by the same origin still works. Both pages suppress the referrer
and request strict content type handling. These page headers leave API
clients and the local access policy unchanged.

Starting with Founder .445, clients can pin `POST /api/v1/control`
to the exact `cube_id` from status in the `X-GROVA-Core` request
header. A different identifier returns HTTP 409 and `CORE_CHANGED`
before command handling. Empty or repeated headers fail framing
with HTTP 400. A missing header preserves legacy API access. This
protects against accidental address reuse on supporting firmware.
The public identifier provides no authentication or confidentiality.

The dashboard remembers the first controller ID in this page. If
another ID appears in a status poll, or the server returns
`CORE_CHANGED`, the page continues displaying status and prevents
further control submissions until reload. Verify the device before
reloading. A reboot with the same controller ID still uses the
existing boot-session checks. Firmware before .445 can ignore the
new header, so verify the address before using older installations.

From .429 local status includes `http_input`. The System view and the
diagnostic download show receive statistics. These counts exclude
the content of requests, addresses and credentials.

| Field | Meaning since boot |
| --- | --- |
| `slots`, `external_slots` | Prepared receivers and the subset with full PSRAM buffers |
| `active`, `max_active` | Waiting requests now and at peak, excluding the request currently in its handler |
| `complete`, `rejected` | Complete frames and framing rejections. A complete frame may still fail route or authorization checks. |
| `idle` | Connections closed or expired without providing any bytes |
| `timeouts`, `disconnected`, `errors` | Partial request deadlines, partial requests closed by the peer and socket errors |
| `max_elapsed_ms` | Longest time from acceptance to an input outcome, including time waiting across passes |
| `max_step_us` | Longest single receive step including framing, excluding route processing and response writes |

From .433 the controller retries missing receive slots at most once
every five seconds. With one slot the next client waits until the
current request completes or expires. With zero slots use local USB
`status` to inspect the counters. An existing slot keeps its frame and
original deadline during recovery. A missing POST body allocation
returns HTTP 503 before command dispatch.

The offline recorder retains validated readings in `http_input_window`.
Peaks and counter changes are separate. The latter need at least two
observations, a matching controller boot and counters without decrease
or saturation. A missing window indicates insufficient instrumentation.

From .384, two operational dashboard GETs can transfer concurrently.
From .592, `GET /` returns the embedded gzip member for an unweighted
`Accept-Encoding` list containing `gzip` and streams decoded HTML
otherwise. Both return `Vary: Accept-Encoding`. Status compression
remains a separate negotiation.
A third reader or an identity request without enough PSRAM for decoding
receives 503 with `DASHBOARD_BUSY` and `Retry-After: 1`. Reload
after a slot becomes available. From .385 local status includes
`dashboard_http_timing` with `active`, `completed`, `timeouts`, `errors`,
`busy`, `max_elapsed_ms` and `max_step_us`. The last two distinguish
the transfer lifetime from one loop step. A completed transfer indicates
local socket acceptance. See [dashboard timing](software-validation.md#founder-dashboard-transfer).

Since Founder `.182`, status declares `http_route_counts_omit_zero: true`.
For the history, automation/profile preview and snapshot timing groups,
a missing route means it has recorded zero responses since boot. Timing and
count fields appear after the first recorded response.

Control accepts JSON, returns `ok` and `message`, and uses HTTP 200 for accepted
commands and 400 for rejected application requests. The controller rejects
control on the provisioning interface with 403 and non-JSON content with 415.
On Founder `.169` and later, status, history, snapshots and
previews also return HTTP 403 with `Cache-Control: no-store`
on the provisioning interface. The setup page uses the WLAN routes.
From `.185`, `POST /api/v1/wifi/direct` requires a first-time setup request
through the controller AP with `X-GROVA-Setup-Request: 1`. A successful
request saves a paused direct configuration. A direct-mode request must
arrive through the AP at its literal HTTP address. Direct control also
requires `X-GROVA-Local-Request: 1`. Direct status reports
`wifi_direct: true` and includes the AP address in `ip`. Station
connectivity remains represented by `wifi_connected`.
The command parser accepts one JSON object followed by optional JSON
whitespace. It rejects duplicate object keys at any level, including
equivalent escaped keys, and requires standard JSON syntax and valid
Unicode. MQTT acknowledgments only include a command ID from JSON that
passes these checks.
The decoded command name and any command ID must be strings without
embedded zero bytes. An ID may use up to 47 bytes.
Founder .265 reports the active IANA identifier in `schedule_timezone` and the
supported values in `schedule_timezones`. A local HTTP control request with
`cmd: "set_schedule_timezone"` and a supported `timezone` requires Pause.
The controller persists Pause before writing the zone. Existing installations
default to Europe/Berlin. A damaged zone record blocks release until repaired
and reports a null active zone. The RTC and epoch timestamps stay in UTC.

On Founder `.180` and later, `set_manual_time` accepts an integer
`epoch_s` from 1 January 2024 through 31 December 2099 UTC. The HTTP
command requires Pause. Status reports `manual_time_available` for
clock availability independently of Pause. The temporary source is
`manual` and lasts until a valid NTP update or reboot. The usual
explicit release is required to resume operation. From Founder .403, a
valid manual time request during a pending restart first persists Pause.
If that fails, the command returns `SETTINGS_STORAGE` without setting
the manual clock or writing the RTC.
From `.181`, System offers **Browserzeit übernehmen**. It confirms the
displayed browser time and binds the command to the current boot.
From `.189`, status marks `manual_time_rtc_available` when the hardware
clock can accept this action. The optional boolean `write_rtc: true`
requires the enabled, detected RTC and verifies the calendar readback
before installing the manual source. A failed hardware write leaves the
current runtime time in place. A valid NTP update replaces the manual
source and resumes normal RTC synchronization.
From .430, a local control request started before a global Pause,
Stop all or operation release may receive HTTP 400 with `CONTROL_CHANGED`.
This applies to releasing operation, starting plans, running a timed
device and positive device, output test or manual fan commands. The
controller compares the operation state when it first reads a request
with the state at dispatch. Even repeated Pause and an intervening
Stop followed by release invalidate older starts. A rejected start
consumes no command ID or pump event. Refresh status and review before
sending a new command. Explicit stops and zero demand still go through
the usual checks.

This protects partially read HTTP requests. It gives no ordering
guarantee for bytes the controller has yet to read, or for a later
client retry. MQTT identity and expiry rules remain separate.

Founder commands accept a `boot_session_id` from the controller status.
If supplied, it must equal the current boot ID. From `.200`, MQTT requires
it for `set_rest_mode` with `enabled:false`, `run_device`, every
`set_device`, positive `set_fan_manual` demand, and `set_rtc_config`
because clock availability can affect automation. Omission is still
accepted for single-device HTTP requests and for MQTT `stop_all`, `stop_device`,
`set_rest_mode` with `enabled:true`, and zero fan demand. Use
`stop_device` for a device stop without a boot ID.
Missing required IDs and mismatches are rejected before settings,
outputs or duplicate tracking can change. From `.204`, every MQTT command
in this boot-bound group must expire within 60 seconds. The controller
holds up to 16 command IDs until their deadlines, including accepted
dispatches whose operation later fails an interlock or storage check.
If all slots hold live IDs, the next command in the group is rejected.
A backward clock step cannot reopen a deadline after its slot has expired.
Explicit MQTT stops still use the ordinary identity and deadline checks.
From .573, `stop_device` requires a complete device ID from `dev1` to
`dev5`. Invalid IDs, including text containing a decoded NUL, return
`COMMAND_VALIDATION` before duplicate tracking or a change to any output.
The corrected stop may reuse the command ID.

From .486 a [mixed output request](equipment.md#output-protection) is rejected
with `COMMAND_VALIDATION` before command ID, pulse event or budget
reservation. A timed request with an additional OFF field cannot start
a pulse. A continuous request with a duration cannot silently outlive it.

From .501 the same early rejection covers a missing or nonpositive
integer duration, invalid event text, a non-Boolean state or a percentage
outside the numeric 0–100 range. A corrected request can use the original
ID after this format error. Profile-specific limits, storage and interlock
checks still apply after dispatch. A rejected operation at that later
stage can consume its ID.

From .491, `run_device` and `set_device` also check an optional
`expected_revision` against the equipment revision at dispatch. A
missing field retains compatibility with earlier clients. A supplied
value must be the current unsigned integer. Stale and malformed values
return `EQUIPMENT_REVISION` before command or event reservation.
The browser includes both the revision and boot session displayed when
the control was created. MQTT clients should include the revision with
their required boot session. Use `stop_device` for a revision-independent
stop.

From .569, the same revision check applies to positive `set_fan_manual`
requests. The dashboard clears an old fan setting when the boot or
assignment changes and sends both identifiers with a positive value.
Zero demand remains independent of the assignment revision. The dashboard
omits both identifiers for that stop. Any supplied boot ID must still match.

The optional [LED-001 profile](equipment.md#manual-led-control) on .556
requires both `boot_session_id` and `expected_revision` for local
`set_device` with integer `percent` from 0 to 100. Zero cancels any ramp.
`stop_device` remains available without that context. Existing profiles
retain their previous command forms. No port is qualified in this build.

Founder .456 [local action groups](equipment.md#local-action-groups) require
the current boot and equipment revision even over HTTP. These requests use
the same 16-entry output deadline window. MQTT cannot submit a group.
From `.205`, a global stop (`stop_all` or `set_rest_mode` with
`enabled:true`) that reaches the command dispatcher can persist Pause
while a Wi-Fi trial or OTA interlock is parking the outputs. The existing
setup-interface access checks still apply. From `.211`, an incomplete
Pause save sets `pause_save_failed:true` and, if no firmware boot fault
takes precedence, reports `PAUSE_SAVE_FAILED`. The running controller
stays paused. The dashboard offers a new Pause request to retry the save.
From .573, a failed Pause save returns `ok:false` and `SETTINGS_STORAGE`
for a global stop, an explicit Pause, a scheduled or automatic device
stop and zero demand on a controlled fan. The message distinguishes
unconfirmed storage from a successful second attempt by `stop_all`.
The original error is retained in both cases. Read fresh status before
retrying or releasing operation.
From .572, release stays blocked in this session until Pause succeeds,
including after a transient failure to save either fan's stopped mode.

From .573, when `pause_save_failed` is true the status includes
`pause_save_reason`. The dashboard displays one reason at a time and
exports only recognized active codes. Older firmware and unknown codes
retain the general warning. A successful Pause removes the field.

| Code | Meaning |
| --- | --- |
| `RECOVERY_INHERITED` | A recovery block was found at startup. Verify Pause before releasing operation. |
| `RECOVERY_CURRENT` | A storage fault in this session caused the controller to save a restart block. |
| `SAVE_UNCONFIRMED` | Storage could not be confirmed. Keep loads isolated through recovery, including any reset. |
| `REST_INVALID` | The Rest byte is invalid or its Pause value could not be confirmed. |
| `INTENT_INVALID` | The operation record is invalid or its Pause value could not be confirmed. |
| `FAN_SAVE` | A stopped fan mode could not be saved after both Pause records verified. |

An active recovery block takes precedence over individual record errors.
Check the full settings status after every repair. The reason is diagnostic
and grants no permission to release operation.

From `.214`, the same flag also marks a malformed operation-intent record
at boot. The application settings check fails until Pause successfully
rewrites that record. This repair keeps the controller paused. Release
requires a separate request and the usual review. From Founder .406,
an unreadable or invalid Rest byte also raises this retry flag and
sets `settings_checks.pause` to false. A missing key on a fresh board
does not trigger this warning.

From Founder .494 a supplied `expires_at_s` must be a positive 32-bit
unsigned integer in epoch seconds. Explicit zero and null fail with
`COMMAND_DEADLINE` before command or pump event reservation. Local
commands that permit an unstamped request can still omit the field.
An expired deadline or unavailable clock blocks a stamped command.

From Founder .498 an explicit `cmd_id` on `run_device`, `set_device`,
`test_output`, `apply_actions` or a release from Pause must be a
nonempty string of at most 47 bytes, with at least one byte other
than space and no ASCII control characters. Null, empty and malformed
values fail with `COMMAND_ID` before reservation. Local commands that
already allow omission can still omit the field. Dedicated Stop and
Pause requests retain their existing identity rules.

For a Founder MQTT client, use fresh `grova/v1/cubes/<id>/telemetry`
or HTTP status for the same controller when reviewing an action.
Publish a non-retained command with that boot ID, a unique `cmd_id`
and a short `expires_at_s`. For example, the JSON body for a reviewed
release has `cmd:"set_rest_mode"`, `enabled:false`, the observed
`boot_session_id` and `expected_revision`, plus the command ID and
deadline. After a boot mismatch, refresh status and review the action
again before creating a new command. The ACK uses the same `cmd_id`
for a rejected command with a valid ID.
From `.199`, `set_rest_mode` with `enabled:false` also accepts an
optional `expected_revision` and checks it against the current
equipment revision. The browser supplies both pins from the release
dialog. From .594 the dashboard requires a status less than nine seconds
old, a valid boot ID and an equipment revision before release or positive
output demand. It also pins positive `test_output` commands to the boot ID.
This does not change the HTTP contract for other clients.
A rejected release leaves Pause and duplicate tracking unchanged.
If detail construction fails, the response preserves its original
HTTP status and `ok` value using a fixed JSON acknowledgment.
After the first dispatched command, `control_http_timing` reports
processing and send duration in microseconds, response bytes and HTTP
status. It also reports peaks, the response count and
`fallback_count` since boot. On `.273`, the header and body of a control acknowledgment share a 250 ms socket write budget. `send_failure_count` counts incomplete acknowledgments. A command may already have taken effect when a client loses its connection. Processing includes command validation,
operation and acknowledgment construction after the body checks.
Control and the three POST previews require an `application/json` media
type and a request body matching a positive `Content-Length`.
From Founder `.203`, a nonempty `Origin` header on these routes must
match the controller's HTTP authority. Host comparison is case-insensitive
and the default port 80 may be omitted. Foreign and opaque origins return
403 before the handler reads the body. Native clients can omit `Origin`.
Direct AP control also requires its existing local request header. Command and
preview fields come from the body. Missing or inconsistent body lengths
return 400. A control request with a declared body over 16 KiB returns
HTTP 400 with `Invalid command JSON` before the application copies the
body from the HTTP server.
For an automatic device or PWM fan, `automation_status.clock_loss_candidate`
indicates configured sensor rules on a continuous output with no calendar
condition. `execution_block` reports the current operating gate.
`evaluated_at_ms` is the controller's wrapping 32-bit millisecond tick,
and `evaluated_age_ms` is the elapsed time at status generation. Both are
null before evaluation. An active block leaves the previous demand visible
as history. Each rule's `age_ms` instead describes its input reading.
The optional `continue_on_clock_loss` boolean belongs to an equipment or
PWM fan row. Only enabled continuous automatic outputs with sensor
rules and no calendar predicate can set it to true. An absent
setting defaults to false. Configuration and backup files with an
enabled setting use equipment schema 6. An output can continue after
clock loss once it has observed a valid clock while released in the
current session. `automation_status.continuing_without_clock` reports
when that path is permitted. See the
[operating gates](architecture.md#continuous-sensor-demand-during-clock-loss).
Normal LAN operation assumes a trusted network. The setup portal has separate
provisioning protection. Do not expose the controller API directly to the internet.

For example, `{"cmd":"set_rest_mode","enabled":true}` requests Pause. Accepted
commands still follow equipment ownership, mode, time and safety requirements.
See [architecture](architecture.md#api-and-mqtt), [command freshness](command-safety.md),
[automation](automation.md) and [history and backup](history-backup.md) for the
current command and data contracts.

### Request error codes

From Founder `.220`, the HTTP request checks return a stable `error`
string alongside the existing `message` and any `ok` field.

| Error | HTTP status | Condition |
| --- | ---: | --- |
| `SETUP_INTERFACE` | 403 | Operational route requested through the provisioning interface. |
| `REQUEST_ORIGIN` | 403 | A supplied origin differs from the controller's HTTP authority. |
| `DIRECT_REQUEST_HEADER` | 403 | Direct AP control is missing the required local request header. |
| `JSON_MEDIA_TYPE` | 415 | The control or preview request does not declare JSON. |
| `REQUEST_BODY_LENGTH` | 400 | The JSON body is absent or its length differs from the declared length. |
| `REQUEST_BODY_TOO_LARGE` | 400 or 413 | The declared body exceeds the control or automation/profile preview limit. |
| `EQUIPMENT_SLOT` | 400 | The saved automation preview has an invalid slot. |

From .266, each failed control command provides a string `error` alongside
`ok: false` and the existing human-readable message. An MQTT acknowledgement
uses the same identifier. A rejected command with no more specific diagnostic
uses `COMMAND_REJECTED`, including when the detailed response could not be built.
The HTTP control handler retains its existing 400 for domain rejections.

| Error family | Codes |
| --- | --- |
| Shape, parameters and identity | `COMMAND_JSON`, `COMMAND_VALIDATION`, `COMMAND_ID` |
| Expiry and replay | `COMMAND_DEADLINE`, `COMMAND_EXPIRED`, `COMMAND_DUPLICATE`, `COMMAND_RESERVATION` |
| Boot or equipment revision | `BOOT_SESSION_REQUIRED`, `BOOT_SESSION_INVALID`, `BOOT_SESSION_CHANGED`, `EQUIPMENT_REVISION` |
| Operation and resources | `CONTROL_INTERLOCK`, `PAUSE_REQUIRED`, `SETTINGS_STORAGE`, `CLOCK_UNAVAILABLE`, `SIGNAL_UNAVAILABLE`, `MQTT_CONFIGURATION` |
| Local time settings | `TIMEZONE_INVALID`, `TIMEZONE_STORAGE` |
| Automation previews | `AUTOMATION_VALIDATION`, `AUTOMATION_NOT_FOUND`, `AUTOMATION_UNAVAILABLE` |
| Snapshot unavailable | `CONFIGURATION_UNAVAILABLE`, `SIGNALS_UNAVAILABLE`, `EVENTS_UNAVAILABLE` |

An unknown operational `/api/v1/` route returns HTTP 404 with `API_NOT_FOUND`.

The climate score retains its route-specific `CLIMATE_SCORE_SIZE` code
with HTTP 413.

From Founder `.221`, the profile role and import previews also return
`PROFILE_VALIDATION` for invalid profiles or bindings,
`PROFILE_FIRMWARE` for an incompatible firmware requirement,
`EQUIPMENT_REVISION` for a stale equipment revision, and
`PROFILE_PREVIEW_UNAVAILABLE` when a preview cannot be prepared.
Oversized profiles and import requests use `REQUEST_BODY_TOO_LARGE`.

### Read-only examples

Replace `http://BOARD` with the controller's HTTP origin.

```sh
curl -fsS http://BOARD/api/v1/status
curl -fsS http://BOARD/api/v1/signals
curl -fsS http://BOARD/api/v1/history/daily
curl -fsS -X POST -H 'Content-Type: application/json' \
  --data-binary @profiles/examples/temperature-ventilation.json \
  http://BOARD/api/v1/profiles/bindings/preview
```

Status includes `hardware_profile`, `equipment_revision` and `rest_mode.enabled`.
Use exact `source` and `signal` values from a history catalog for a series
query. The binding preview accepts the checked-in profile file as its JSON
body and reports `equipment_revision` and `missing_required_candidates`.
No configuration is saved by these requests.

### WLAN diagnostics

A commissioned Founder opens its protected setup AP once after 60 seconds
without a station IP. Station retries continue throughout the outage. The
passive AP closes after ten minutes. A credential trial already in progress
may finish first. A new connection with an IP rearms recovery for the next
outage. Passive recovery preserves the operating mode and saved credentials.
Local setup, initial commissioning and saved direct mode have separate lifetimes.

Founder status includes `wifi_rssi_dbm` when the WLAN station has an IP
address and the radio reports a negative signal-strength reading. System
displays the value in dBm and includes it in the diagnostics download.
When the link or reading is unavailable, the field is omitted.

### Automation demand preview

`GET /api/v1/automation/preview?slot=5` evaluates the saved automatic
rules against current cached readings using a copy of the rule state.
Slots 0–4 represent equipment entries and 5–6 native fans. The response
includes the slot, equipment revision, timed-device flag and standard
rule diagnostics. It omits the execution block because the preview
calculates demand without checking operational interlocks or applying it.
`automation_status.condition_requires_calendar` identifies a configured
condition containing a time window or date range, at any nesting depth.
Saved-rule preview leaves the live rule state untouched. Neither preview
route writes outputs, records events, advances timed runs or changes the
stored configuration. The same rules apply to test readings, historical
replay and rejected requests.
In the Devices view, **Gespeicherte Regeln simulieren** shows the current
demand and winning rule for an automatic device. It works while paused.
Invalid slots return 400, the setup network returns 403, and slots without
automatic equipment return 404. The response is not cached.
Both preview routes limit the JSON response to 32 KiB and return HTTP 503
if a complete response cannot be constructed.

#### Calendar-dependent preview

From Founder .289, a preview with a valid clock and a configured calendar
condition includes `calendar_preview`. A separately supplied condition has
its own `condition.calendar_preview`. Both contain `inputs: "fixed"`,
`until_epoch_s` and `next_epoch_s`. When the complete condition changes
within 24 elapsed hours, `next_epoch_s` identifies the first change and
`result` gives its three-valued outcome. A null next timestamp means the
condition stays the same with the observed sensor values and quality.
Missing time and sensor-only conditions omit the preview. Weekdays, date
ranges and DST use the controller timezone. This read-only simulation makes
no prediction about future sensor values or physical output operation.

`POST /api/v1/automation/preview` accepts JSON with `slot` and
`configuration` (the proposed equipment configuration, including
`expected_revision`). It validates the full draft through the normal
configuration validator and simulates the selected draft rule with fresh
rule state and current cached readings. The first evaluation may report a
pending delay. The UI identifies the waiting rule and its remaining delay at the time of evaluation. Select **Entwurf simulieren** in the last step of the device wizard to use it before saving. This request does not release Pause, store settings, or
command outputs. Invalid or stale drafts return 400; oversized bodies
return 413. The setup network is denied.
The draft uses the same strict JSON object reader as control and
portable profile previews. Equipment text fields used as names or
identifiers reject embedded zero bytes.

The optional `test_readings` array has one entry per selected device rule
in priority order. A finite JSON number supplies a fresh simulated reading
in the rule's native unit. A null entry uses the current cached reading.
Repeated references to the same signal share the simulated reading and
conflicting values are rejected. The response sets `has_test_readings`
when any substitution is applied. Values are limited to ±1e9.
In the device wizard review, **Optionale Testmesswerte** provides one input
per distinct rule signal. Leave a field empty to use the controller reading.

A single preview may also supply `condition`, a bounded expression for
testing combinations before saving. Nodes use `op`: `and`/`or` take at
least two `args`, `not` takes one, and `above_target`/`below_target`
take a zero-based `rule` index. Limits are four levels and 15 nodes.
For AND, any false child makes the group false. For OR, any true child
makes the group true. Otherwise an unknown child makes the group unknown.
NOT leaves unknown unchanged. The same evaluation applies when the preview
returns each child verdict.
The operators `gt`, `ge`, `lt`, `le`, `eq` and `ne` take the left
`rule` and either a numeric `value` in its native unit or a second
`right_rule` with the same measurement quantity. For numeric comparisons,
differences within one part per million of the greater magnitude (with
a minimum absolute tolerance of 0.000001) count as equal. `is_valid`
and `is_invalid` test whether a rule input is usable. `within` and
`outside` take a `rule` plus inclusive numeric `lower` and `upper` bounds.
A sensor-to-sensor comparison accepts an optional `offset` in the shared
unit which is added to the right reading. Two valid samples more than
two seconds apart yield unknown. From .304 replay compares the measured ages
at capture time for physical, physical air-VPD and named virtual series.
The optional age buffer uses 15,360 bytes of PSRAM. If its allocation failed,
a retained value still supports a single-input condition but a two-reading
comparison yields unknown. `history_capture_timing.sample_ages_retained`
reports allocation after the first capture.

With .305 a numeric comparison may add an integer `lookback_minutes` from
1 to 59 to its `right_rule`. The right rule may be the left rule itself.
For example, `{"op":"gt","rule":0,"right_rule":0,"lookback_minutes":5,"offset":2}`
tests whether the latest reading exceeds its earlier value by more than two
native units (subject to the comparator tolerance). The time anchor is the
left measurement's uptime. The controller chooses the newest capture at or
before the requested point. The actual right measurement must be no more
than 30 seconds older than that point. A missing sample in the selected
capture, unknown timing, insufficient retention or a reboot yields unknown.
The existing missing-input fallback and limit actions retain priority.
The editor calls this operand **Früherer Messwert**. Saved rules, draft
simulation and historical replay use the same lookup. A supplied synthetic
left input in a draft is dated at the preview time.

From .306, a current saved-rule simulation reports `historical_operands`
for its configured condition. A separate draft expression returns its
evidence under `condition.historical_operands`. Each historical leaf has
its zero-based node, source, quantity, lookback and reason. An available
reading includes its value, requested uptime, capture uptime and measured
sample uptime. Missing left input, capture, source, sample, timing and an
over-age reading are distinguished. Capture and sample timestamps use the
board's 32-bit uptime. The browser reports the distance from the requested
point using wrap-safe subtraction.

The .307 operators `trend_above` and `trend_below` accept a rule, a window
of 1, 5 or 15 minutes, and a finite `per_minute` threshold in the signal's
native unit per minute. The controller fits a line to the exact source's
measured values and sample uptimes, ending at the newest retained capture
at or before evaluation. It includes samples back to the first one covering
the full window. At least three samples, known ages, a fresh current input,
and strictly ordered measurements are required. A gap over 45 seconds in
captures or measured samples, an over-age endpoint or a missing reading
yields unknown. Strict comparisons apply the existing numeric tolerance.
Cached fits expire at the next capture. Replay fits only observations
available by its frame time. Current simulations include per-node `trends`
with source, quantity, sample count, measured span and rate or reason.
Synthetic draft values never contribute points to a measured trend.

The predicates `mean_above` and `mean_below` take `rule`, `minutes` (1, 5
or 15) and a finite `value` in the signal's native unit. They integrate
linearly between measured samples, clipping the oldest segment exactly at
the window boundary. The window ends at the newest retained measurement.
At least three samples, full window coverage, known sample ages below 10 s
and capture and sample gaps of at most 45 s are required. The endpoint
freshness and current-input checks follow the trend rules above. Preview
reports the mean or a reason in `window_means`. Historical replay uses the
evidence available at each frame.

For a numeric comparison with a constant, add `"median_samples": 3` or
`5` to compare the trailing median of the rule's exact source. Omit it to
use the current raw measurement. The current input must be valid with known
sample time. All retained values need known ages below the input stale
threshold, ordered measurement times and contiguous captures (at most 45 s
apart). The newest measurement must be within 45 s of evaluation. Missing
evidence returns unknown. Replay ends the median window at the frame being
evaluated. Preview evidence in `medians` gives the requested width and
filtered value or reason, alongside the raw value when available.

The median gates normal demand. Existing raw limit actions and the
missing-input fallback keep their priority. At the nominal 30 s cadence,
a sustained step needs two new captures for a three-sample window and three
for a five-sample window once the window is full. This delay must be
considered when qualifying a particular sensor and load.

From .308, a numeric comparator can select `right_target_rule` instead of
`right_rule` or a constant. The selected rule must have the same quantity.
Its configured target and optional signed offset supply the comparison
value. This also reads the target installed by an imported portable profile.
A draft reads its own proposed configuration. This operand has no sample
timestamp or lookback. The ordinary equipment fallback for unavailable
required sensor inputs still applies. In current simulations, `target_operands`
shows the resolved target, offset and comparison value.

The response reports `condition.result` and `gated_demand_percent` (zero
when false and null when unknown). It also returns the validated tree as `condition.expression` in the same input format. The preview expression is ephemeral. The response supplies individual
verdicts in `condition.nodes` (or `configured_condition_nodes` for
a stored expression) in tree preorder so the wizard can annotate each
operator. Every child is included, even when another child determines
the result of its group. Use **Zusätzliche Bedingungen**
in the wizard review to build and test groups visually. Each AND or OR group can contain multiple operands. The four-level and 15-node limits apply in the wizard.
The expression applies to current, simulated or historical inputs.

Set `replay_minutes` to an integer from 1 to 60 instead of supplying
`test_readings` to replay retained raw captures. `history_replay.frames`
contains uptime, optional UTC time, demand, zero-based winning rule (-1
for none) and a missing-rule bit mask. When a condition is supplied,
each frame also reports `condition_result` and `gated_demand_percent`.
The underlying rule evaluation and state progression stay intact. Simulation starts with fresh rule
state, runs oldest to newest and resets state across capture gaps longer
than twice the capture interval. A missing series or sample remains missing,
with the normal rule fallback. Replay approximates the behavior at capture
times. It does not resolve transitions between captures, enforce actuator
interlocks, or simulate actual pump runs.
In the wizard review, select a **Verlauf** period under **Messwerte für
die Simulation**. The result shows capture coverage and demand and allows
inspection of each capture, including missing inputs and the winning rule.

The optional boolean `temperature_preview` belongs only on a draft
history replay. When true, it requires one linear temperature rule
on an enabled fixed fan slot, without a source policy or condition.
The normal frames remain unchanged. The separate
`history_replay.temperature_preview` contains `ahead_s` (300),
`percent` aligned with the ordinary frames and a zero-based
`rollback_index` or null. A null comparison means that only the ordinary
frame is available. The [forecast comparison](history-backup.md#forecast-comparison)
has no actuator path or saved enable switch.

From .537 a measured or projected limit crossing keeps the ordinary
frame's demand throughout the configured delay. The comparison neither
increases that demand nor triggers the limit action early.

From .483, `reason` reports the first failed check at rollback, or the
last unavailable point if the comparison never qualified. It is absent
when qualification lasts to the end. Before qualification, `no_history`,
`no_source` and `warmup` identify missing history, an absent series and
fewer than 20 captures. The remaining checks cover `input_quality`,
`spacing`, `horizon`, `prior_fit`, `prior_error`, `current_fit` and
`range`. Once qualified, the first null must coincide with
`rollback_index` and all later comparison values must remain null.

From .490 `horizon` also covers a measurement that falls more than
five seconds from the forecast target, even if two equally old readings
were measured exactly five minutes apart. The fit uses capture times.

From .356 a replay may include `replay_rule_priority` (1 through 6) for one
rule with an explicitly assigned source policy. The response's
`history_replay.source_policy` identifies the priority, signal, ordered source
IDs, quorum and allowed spread. Every frame then carries `source_selection`
as an array of the zero-based source index (null if unavailable), selection
reason and primary quality. The wizard can display these decisions per frame.
The reconstructed decision reflects the samples available in the RAM ring.

The `time_window` operator takes integer `start_minute` and
`end_minute` values in local wall-clock minutes. Start is inclusive
and end exclusive. An end earlier than start wraps through midnight.
An end of 1440 means the end of the day. Equal boundaries are rejected.
Live evaluation uses the controller schedule clock and replay uses each
capture's UTC time converted to the same timezone. Missing time is unknown.
Existing monotonic runtime protections and pulse replay guards still apply.
The optional `weekdays` mask uses bit 0 for Monday through bit 6 for Sunday.
Omitting it selects all days. An overnight window uses the day on which
it started, including after midnight. In the wizard choose **Tägliches
Zeitfenster** and set start and end times and at least one start day.

The `date_range` operator accepts inclusive local Gregorian
`start_date` and `end_date` values as integers in YYYYMMDD format,
with years from 2000 to 9999. Invalid dates and reversed ranges are
rejected. A missing local date yields unknown. In the wizard select
**Datumsbereich** and enter the first and last days.

Automatic configurations accept `automation.demand_policy`: `highest`
(default), `lowest` (including zero), `priority` (first nonzero normal
demand in rule order), `exclusive` (exactly one nonzero normal demand),
or [`branches`](#block-actions) (two explicit actions).
With `exclusive`, two or more active rules produce zero normal demand,
`winning_rule: -1` and `NORMAL_CONFLICT`, even if the percentages match.
The individual rules retain their requested percentages in diagnostics.
This decision applies to one device. Zero demand prevents a new automatic
pulse and interrupts an active automatic pulse. The existing cooldown governs
the next start. From .443, a pending automatic pump demand can show
`PUMP_COOLDOWN`, `PUMP_CLOCK_REVERSED` (UTC before the stored entry)
or `PUMP_MINUTE_USED` (the same or a later local occurrence was already
consumed) in `automation_status.execution_block` and the equipment
`reason`. These describe the latest equipment pass. A positive demand
and a winning rule can coexist with zero drive. On clock reversal the
cooldown counter cannot predict the next eligible start. A later local
minute and all other gates still have to permit operation.
From .481 the consumed minute and sensor cooldown consider both the
logical slot and physical switch port. After reassignment the reported
`cooldown_remaining_s` can reflect a different slot's previous use of
that port. `last_run` continues to describe the current slot's history.
From .510 the displayed wait is the longer of the stored calendar
guard and the same-boot off interval on the slot and port. Remaining
fractions of a second round up. No API or journal schema changed.
  From .473, a failed start after the reservation can show
  `PUMP_INPUT_CHANGED` (stale, changed or no longer supported by the
  selected source policy) or `PUMP_TIME_CHANGED` (clock, budget day,
  changed sensor minute or a superseded or expired scheduled occurrence).
  The failed occurrence stays consumed and the journal records
  `START_FAILED`. Current interlocks such as an unavailable clock can
  take precedence in the displayed reason.
The live evaluator logs `NORMAL_CONFLICT` once when the normal
conflict becomes active, and `NORMAL_CONFLICT_ENDED` on the first later
evaluation with another decision. Simulations leave the event log untouched.
Portable profile automation defaults accept highest, lowest and priority.
Other ties follow rule order. Missing input and
explicit limit actions retain precedence. A non-default policy upgrades
stored configurations to schema 3 so earlier firmware rejects the file
instead of silently assuming highest demand.

On PWM and 0–10 V automatic outputs, a rule may include a `curve` of
two to six objects with numeric `input` and integer `percent` (0–100).
Inputs must strictly increase. Percentages must be monotonic in either
direction. The controller interpolates between points, rounds to whole
percent, and clamps outside the point range to the nearest endpoint.
The curve replaces the proportional normal demand. The existing delay
and hysteresis still govern limit actions. Optional `curve_hysteresis`
holds the last accepted input until the measurement moves by that amount.
Optional `curve_slew_pct_s` limits the normal curve contribution's change
in percentage points per second. Zero disables each setting. The first
valid sample and the first after input loss initialize the curve directly.
Neither setting delays limit actions, fallback or an output stop.
Nonzero settings require configuration schema 5. Missing input, limit overrides and
output interlocks retain precedence. Presence of a curve requires
configuration schema 4. In the device wizard choose **Eigene Kennlinie** under **Leistungsberechnung** to enter points and test them in the draft simulation.

### Saved automation conditions

A validated condition can be included as `automation.condition` in the
normal equipment configuration. Saved trees use the same four-level and
15-node limits as the preview. Invalid trees are rejected before the
equipment revision or stored configuration changes. For policies other
than `branches`, a false or unknown condition blocks normal demand only. Configured limit actions and missing-input fallback
retain priority, and all requests still pass through existing output
interlocks. Diagnostics report the configured condition result when the
rule evaluation is available. The controller persists configurations with
conditions as schema 2 or higher. Schema 1 remains supported. Firmware that only
supports schema 1 rejects schema 2 instead of ignoring the condition.
In the wizard review, **Zusätzliche Bedingungen** can test a temporary
expression or include it in **Pausiert speichern**. Existing expressions
are prefilled and can be removed explicitly. While a saved expression
exists, the editor guards ordering and identity of referenced rules. The review also displays a plain-language expression as the condition is edited.

### Block actions

[The graphical editor](rule-blocks.md) stores `automation.demand_policy`
as `branches`. It uses the regular `configure_equipment` command, Paused
save, revision check and explicit release. The controller stores and
exports schema 10 whenever a branch rule is present, including inactive
rules. Older schema labels on an imported branch configuration are rejected.
Backups with zones may use schema 9 or 10.

Each of the one to six rules supplies one named source, signal and target.
Set `band` to 1, `hysteresis` and `delay_s` to 0. Use direction `lower` for
`gt` or `ge`, and `raise` for `lt` or `le`. Each comparison references its own
rule index as both `rule` and `right_target_rule` in array order. For one
rule, use that comparison as `condition`. For two or more, group the
comparisons under a single `and` or `or`. Curves, limits, source policies,
offsets, additional gates and pulse devices cannot be combined with this
policy.

```json
{
  "demand_policy": "branches",
  "then_percent": 80,
  "else_percent": 30,
  "fallback_percent": 0,
  "rules": [
    {"source":"SHT4x@ch0/0x44","signal":"climate.temperature_c","target":26,"direction":"lower","band":1,"hysteresis":0,"delay_s":0},
    {"source":"SHT4x@ch0/0x44","signal":"climate.humidity_pct","target":70,"direction":"lower","band":1,"hysteresis":0,"delay_s":0}
  ],
  "condition": {"op":"and","args":[
    {"op":"gt","rule":0,"right_target_rule":0},
    {"op":"gt","rule":1,"right_target_rule":1}
  ]}
}
```

All three percentages are required integers from 0 to 100. Switched
loads accept 0 or 100 only. Then and Else must differ. A missing input
selects `fallback_percent` before the combined condition, even with OR.
Otherwise true selects `then_percent` (`BRANCH_THEN`), false selects
`else_percent` (`BRANCH_ELSE`) and an unresolved result requests zero.
The group owns the decision, so `winning_rule` is -1 while a branch is
selected. Preview and history replay use the same evaluation.

### Profile phase clock

Founder .463 local status includes `profile_phase`. A readable record
reports `settings_ok`, `revision`, `generation` and `count`. With a plan
it also reports profile ID and version, zero-based `position`, current
`id`, optional `next_id`, `minimum_active_s`, `active_s`, `saved_active_s`,
`unsaved`, `armed` and `counting`. Counts are whole seconds. Saves retain
partial seconds. This optional record never grants or blocks operation.

Local `profile_phase` commands require saved Pause, an idle output test,
the current `boot_session_id`, `expected_revision`, `expected_generation`
and `confirm: true`. The generation changes on timing edges as well as
commands. `action` selects one of the following operations.

| Action | Effect |
| --- | --- |
| `install` | Require an empty cursor and `profile_id`, `profile_version` and `phases` following the [portable format](PROFILE_FORMAT.md). Arm the clock. |
| `arm` | After a restart, enable counting on the next release. No storage write. |
| `save` | Checkpoint the unsaved active duration. |
| `next` | Require an armed clock, the current minimum and a successor. Persist one transition. |
| `clear` | Remove the local plan and retain its next revision. |

The checksummed version 1 `founder-app/phase-cursor` record occupies
112 bytes plus 56 per phase, up to 1,008 bytes. A cleared record uses
12 bytes. Missing storage starts empty. An invalid or uncertain record
withholds the clock. After a lost reply, read the current revision and
position before deciding on another command. No polling or operating
interval writes progress. The clock has no MQTT command or output action.

### Profile role candidates

`GET /api/v1/profiles/catalog` returns a read-only, 64 KiB bounded
`grova-bundled-profile-catalog` (schema 1). Each entry carries its
display metadata and the exact portable profile as a JSON string. The
build verifies the catalog index and package hashes before bundling the
curated examples. Selecting a profile in Settings sends it through the
same role checks and paused save workflow as a local file.

`POST /api/v1/profiles/bindings/preview` accepts a portable
`grova-application-profile` JSON document of up to 12 KiB and five nested
object or array levels. Both previews require valid UTF-8 for raw string
content, double quotes for keys and string values, JSON number and escape
syntax, and paired Unicode surrogates.
They accept only JSON whitespace after the closing brace and reject duplicate
keys throughout the request. The binding preview validates
the allowed top-level fields, automation object shape, role declarations,
profile ID, version and the required
profile text fields. Both previews return 400 if the optional
`minimum_firmware_version` fails to match the running firmware version
exactly. Candidate construction starts only after this check. Both
previews require one to eight valid UTF-8 safety notes,
each containing 1 to 400 Unicode code points. Invalid notes return 400
from either profile preview. Schema 2 additionally requires a validated
[overview preset or phase plan](PROFILE_FORMAT.md#portable-profile-schema-2). The binding preview returns matching
detected sensor sources (with quality) and existing equipment slots by
declared capability. The
response contains `equipment_revision` and `missing_required_candidates`.
An empty candidate list for an optional role does not set that flag.
Both previews return 503 when the shared candidate report exceeds 12 KiB.
The binding preview always returns complete candidate lists on success.
Both previews derive source quality from the physical, named and configured
MQTT input caches at a single observation time. From Founder .330 a matching
MQTT role candidate carries its exact `mqtt/<id>` source and current quality.
A removed binding ceases to be a candidate at import preview. A physically present air VPD source
without a usable reading retains the `UNAVAILABLE` label.
Founder .547 accepts all 14 named climate signals as
[portable sensor roles](PROFILE_FORMAT.md#portable-profile-schema-1).
Candidates carry the quality of the exact signal on the named source.
An estimated variant cannot satisfy a role requesting the measured variant.
The binding preview also checks portable rule ranges, references and
pulse settings. Local equipment validation occurs in the import preview
after binding. Both endpoints are read-only. The setup network
cannot invoke it. Validate the full package with the host profile validator.

### Profile import preview

From Founder .468 a bound automatic role with a zone carries its
`zone` ID on both the change and the proposed equipment or fan row.
The configuration uses schema 9 when any row has this field, or schema
10 if it also contains block actions. It accepts
one lower-case profile identifier per automatic device, up to 48 ASCII
bytes. A fixed fan port must be enabled. The field cannot represent a
second owner. Duplicate slots, channel conflicts and occupied power
companions reject the entire proposal.

The usual full replacement command, readback and release checks apply.
Include each retained zone when replacing an assignment. Omitting the
field in a replacement removes the association. The status row and the
equipment backup return the saved ID. A zone has no separate release
command. Core-wide Pause and device limits apply to all zones.

`POST /api/v1/profiles/import/preview` accepts a `profile` plus
`expected_revision`, `sensor_bindings` (role to source ID), and
`device_bindings` (role to equipment slot). It rechecks candidates,
required roles and unique equipment assignments. It checks portable
automation options, rule ranges and sensor role references even for
unassigned optional devices. A valid unassigned entry is skipped.
Invalid portable automation returns 400. Bound rules are resolved and
checked by the regular device configuration validator. A stale revision
returns 409. The request is limited to 14 KiB and six nested object or
array levels including the wrapper. Unknown request fields return 400.
The compact JSON representation of the nested profile is limited to
12 KiB. Exceeding either byte limit returns 413.

The current preview can add sensor rules to assigned manual devices
with no existing rules. It returns changes and a proposed configuration
with `start_plans: false`. Both previews validate the portable profile
before returning candidates or a configuration draft. The offline
validator checks the same versioned contract, and can also verify the
package catalog.

The Settings workflow rechecks the preview and downloads the matching
equipment backup before sending the configuration to `POST /api/v1/control`
with `cmd: "configure_equipment"`, `expected_revision` and
`pause_before_save: true`. Founder .260 rejects explicit JSON null for
`start_plans`, `pause_before_save` and `expected_revision` on equipment
saves. Omitted optional fields retain their defaults. For a paused save
requested through `pause_before_save`, the expected revision must be a current
unsigned 32-bit equipment revision. A missing, invalid or stale revision
is rejected before changing Pause or equipment. The controller validates,
persists Pause and then saves the configuration. Combining this option with
`start_plans: true` is rejected. A save failure after Pause leaves
operation paused.

From Founder .390, startup checks a pending schedule release against the
loaded settings before the first local control request. If equipment
storage is unreadable or a pinned value differs, the controller attempts
to persist Pause and reports `schedule_resume_error`. If Pause could not
be saved, `pause_save_failed` is also set.

When already paused with a pending release or failed Pause write,
`configure_equipment` validates the request and persists Pause before
changing assignments. If that fails, it returns `SETTINGS_STORAGE` and
leaves the assignment unchanged. Saving a repaired configuration with
`start_plans` omitted or false leaves schedules paused even if it exactly
matches the former release. An explicit release is still required.
From .572 a failed Pause with readable records can be retried by a
paused equipment save in the same session. A simultaneous plan start
is rejected before writing. A recovery block found at startup requires
a separate Pause or a reviewed `pause_before_save` request.

From Founder .391, if the operation record or Rest byte could not be
read at boot, an ordinary equipment save returns `PAUSE_REQUIRED` and
leaves stored data unchanged. Persist Pause with `stop_all` first, or
request `pause_before_save: true` with the current `expected_revision`.
The latter still validates the proposed assignment before writing Pause.
The controller must be able to persist and verify both Pause records.

### Event snapshot

`GET /api/v1/events` returns `event_log` with the same fields and
newest-first ordering as the full status response. It includes the volatile
buffer's capacity, retained count, total and overwritten count. Sequence
numbers are local to the current boot. The response uses
`Cache-Control: no-store`; if serialization cannot complete, the server
returns HTTP 503. Reading the endpoint never clears or acknowledges events.

From Founder `.226`, use `limit=1` through `limit=64` to request a
page. Pass the returned `next_before_sequence` as `before_sequence` on
the next request to retrieve older retained events. The cursor excludes
the event with that sequence. A null cursor marks the end of retained
history. Paged responses add `returned_count` and keep the original
`count` as the number of retained events. Invalid pagination parameters
return HTTP 400 with `EVENT_PAGE_QUERY`. Start a fresh request after
a reboot because the event sequence is boot-local.

From Founder `.241`, paged responses include `boot_session_id`.
Pass it with the cursor on later requests to require the same boot.
A different boot returns HTTP 409 with `EVENT_PAGE_BOOT_SESSION`.
Malformed session IDs return HTTP 400 with `EVENT_PAGE_QUERY`.

From Founder `.240`, each event has `severity` set to `info` or
`warning`. Input loss, active or required fallback, limit breaches
and boot reasons that suppress automatic schedule resume are warnings.
Recovery, ordinary boot and operation changes are informational. The
dashboard can show warnings only and its JSON download contains the
full retained event log.
From `.242`, events also include `category` with the values
`system`, `configuration`, `operation` and `automation`.
The dashboard can combine category and severity filters. Under History, the
event log has its own German/English selector. It stores the choice in that
browser and formats event values and dates in the selected locale using the
Core's schedule timezone. Unknown event codes remain visible. The downloaded
JSON retains the original machine-readable identifiers and numeric values.
From `.493` the same selector also translates the central warning panel,
including rule limits, pump blocks, recovery hints and links to diagnostics.
An unrecognised limit remains unknown with its code. Switching language
preserves the receipt time and any offline warning. Device names, source IDs
and the rest of the control interface retain their own display settings.
From .496 the event language also applies to the history chart's event
markers and list. The chart and period table share their own language
preference. See [history exports](history-backup.md) for display details.

From .504 this language choice also covers the connection and output
status, Pause control, release review and changed-controller warning.
Switching languages preserves the reviewed boot and revision. While
checking a newly visible page, output state remains unknown until the
status returns. A lost connection blocks confirmation. If the Core ID
changes, both the header control and dialog confirmation stay disabled
until a reload. Check the address and controller before reloading.

From .506 the next scheduled action uses the same language. The card
shows connection status while waiting for fresh data. A missing action
on a synchronized, enabled schedule means there is no change in the next
24 hours. An invalid time, day, name or demand instead makes the action
unverifiable. The device name stays as configured. The preview neither
issues commands nor confirms execution.

Local status also contains `schedule_changes`, keyed by output ID such as
`OUT5_1` or `FAN1`. Each forecast includes `minute`, `days_ahead` (0–2)
and `percent`. A pulse also reports the selected slot's `runtime_ms`.
A missing port has no available forecast in the 24-hour window. The map
can include regular schedule changes during Pause. The global `next_action`
is still withheld while operation is blocked. MQTT omits the map.

### Optional host event webhook

On a gateway, set `GROVA_EVENT_WEBHOOK` to the intended receiver URL and run
the following once per polling interval (for example every 15 seconds):

```sh
python tools/founder_event_webhook.py http://CONTROLLER CUBE_ID ./founder-events.sqlite
```

The first successful status read establishes a baseline. Subsequent polls
batch new warnings and the recovery events `INPUT_RECOVERED`, `LIMIT_CLEARED`
`FALLBACK_ENDED` and `NORMAL_CONFLICT_ENDED` in sequence order. Use `--device dev1` to select a port
or `--warnings-only` to omit recoveries. Keep a separate state file per
controller, destination and filter. The webhook receives controller and boot
IDs, sequence numbers, event types, severity and available device, priority
and timing fields. Device IDs and numeric fields are validated before delivery.
An unfamiliar warning type is sent as `UNKNOWN_EVENT` so its label stays local.
A gap beyond the 64 retained events appears as
`omitted_sequences`, counting all missed events before filtering.

The gateway sends at most one batch per minute per subscription. HTTP 2xx
acknowledges the batch and restores the normal 60-second interval measured
from the start of the successful attempt. Other results retry after 60,
120 and 240 seconds. A late reply cannot shorten a newer retry reservation.
After four unsuccessful attempts, the next eligible poll reports
`unacknowledged` and releases the batch. Monitor nonzero exit codes for
failed delivery or invalid input. Restarts preserve pending deliveries.
A receiver that deduplicates the `Idempotency-Key` can suppress repeats
after a lost response. An unavailable or incomplete status response leaves
the cursor unchanged. A pending batch can retry while the controller is
offline. The gateway follows no redirects. A long outage can outlast the
controller's volatile ring or span an unobserved boot.

Run `python tests/controller/event_webhook_test.py` for the loopback
HTTP acceptance with synthetic Founder status and an isolated receiver.
Run `python tests/controller/event_webhook_interop.py` for the two-minute
CLI drill. It stops a separate loopback receiver, starts a fresh gateway
process for each poll, restores the receiver and verifies one warning
followed by one recovery across two real cooldown windows.

### Shared dashboard layout

From Founder `.227`, `GET /api/v1/dashboard/layout` returns the optional
shared layout with `version`, `revision` and `layout`. An unset layout
returns version 1, revision 0 and a null layout. The layout uses the
dashboard's card identifiers in `hidden`, `order`, `wide` and
`sourceCards`, and quantity/source pairs under `sources`.

The local control command `set_dashboard_layout` accepts `layout` and
`expected_layout_revision`. It validates the fields, checks the
revision and saves one versioned record up to 8 KiB. A stale revision
or write failure leaves the previous record available. The browser
also includes the current `boot_session_id`. The command changes
dashboard presentation without modifying equipment or operation state.
From `.232`, `reset_dashboard_layout` uses the same revision check
and stores the default card layout. The browser asks for confirmation
before issuing the command.
From `.239`, rejected saves and resets retain HTTP 400, `ok` and
`message` and include a stable `error` field.

| Error | Condition |
| --- | --- |
| `DASHBOARD_LAYOUT_INVALID` | Invalid layout or expected revision. |
| `DASHBOARD_LAYOUT_REVISION` | Expected revision differs from the stored revision. |
| `DASHBOARD_LAYOUT_REVISION_LIMIT` | The current revision cannot be incremented. |
| `DASHBOARD_LAYOUT_UNAVAILABLE` | The existing layout cannot be read. |
| `DASHBOARD_LAYOUT_SERIALIZE` | The next layout record could not be built within its storage limit. |
| `DASHBOARD_LAYOUT_WRITE` | The storage write failed. |

From Founder .421, conflicting key lookups return HTTP 503 for a dashboard
read and DASHBOARD_LAYOUT_UNAVAILABLE for a save or reset. Revision zero
is reserved for a confirmed empty layout store. For OLED preferences a
conflicting lookup selects the safe default for that field without using
a potentially older legacy value.

### Signal snapshot

`GET /api/v1/signals` returns a local read-only snapshot as JSON with
`Cache-Control: no-store`. The `devices` array contains the same physical
device and measurement records as `GET /api/v1/status`. The `virtual_sensors`
object contains the compact versioned snapshot used by MQTT, including its
configuration revision and named signal records. Each measurement retains
its existing source, signal ID, unit and quality. Use `/api/v1/status` for
controller state or detailed virtual sensor settings.

A successful snapshot returns HTTP 200. If either the device section or
the compact virtual snapshot cannot be written completely, the endpoint
returns HTTP 503 with error `SIGNALS_UNAVAILABLE`.

From Founder .270, add exactly one `source` and one `signal` query parameter
to read one measurement. For example, `source=SHT4x%40ch0%2F0x44` and
`signal=climate.temperature_c` select the temperature on mux channel 0.
The result contains `source`, `signal`, `unit`, `value`, `quality`,
`sampled_at_ms` and `age_ms`. Both times use controller uptime. Missing
samples have null times. Missing, stale and invalid results have null values.
Named virtual sources use the same fields and quantity IDs as automation.
An unavailable source for a supported quantity returns 200 with missing
quality. Invalid or incomplete pairs return 400 (`SIGNAL_QUERY`).
An unsupported quantity returns 404 (`SIGNAL_NOT_FOUND`).

Founder .576 adds `distance.mm` in `mm`. For the VL53L0X on channel 3,
request `/api/v1/signals?source=VL53L0X%40ch3%2F0x29&signal=distance.mm`.
The selected distance also appears in `environment.distance_mm` in
status. Bad range status, loss of the device or a conversion timeout
invalidates the reading. No target is reported as a missing value.

From .577 a ready VL53L0X that rejected its last shot reports
`devices[].reading_issue`. A completed measurement outside 30–2000 mm
gives `out_of_range`. An invalid device or interrupt status gives
`invalid_range` even if the raw distance looks plausible. Both leave
the signal missing. The field disappears on recovery or driver reset.

From .579, configuration previews, saves and equipment restores check the
target, optional minimum and maximum and every curve input against the
source's limits. Both endpoints are inclusive. A VL53L0X accepts 30–2000 mm.
For `mqtt/` sources the [gateway limits](#external-mqtt-sensor-inputs)
apply, including 0–100000 mm for distance. Loading existing settings at
boot preserves the stored rules. Review out-of-range values before the
next save.

### Soil status

From .595, Founder status can include a top-level `soil` array. It is
omitted when no candidate is identified. Each entry includes the isolated
TCA9548A `channel` (0–7), a `status` of `measuring`, `ranging`, `saturated`,
`ok` or `stale`, and four `zones`. Each zone carries a `zone` number
(1 at the bottom through 4 at the top), `pf` in picofarads and `age_ms`.
The age is null before acquisition. Missing or unusable readings have null
capacitance. A numeric zero is valid. Discard expired readings at 10 seconds
including time since receiving status. Raw pF alone cannot establish moisture.
Soil has no automation source or history series in this version.

Discovery checks the root bus, the port's 0x50, 0x54 and 0x5C responses,
then both FDC1004 identification registers. In .595 this identified a
compatible chip without reading any EEPROM data. A pair at 0x54 and 0x5C blocks generic
profile access to those addresses and 0x50 on that port. A standalone
0x5C device on another channel remains eligible for a profile.

From .596, each Soil entry adds an `instance` per observed attachment,
`sample_ms` from the first zone of a completed sweep (null before acquisition),
and `capdac` per zone. Treat the boot session, instance and channel together
as temporary. They cannot prove the identity of an unlabelled module.
The `eeprom` object reports `id`, `a` and `b` separately as well as `state`.

| State | Meaning |
| --- | --- |
| `reading`, `io_error` | Pending, short, failed or expired read. Keep raw readings available. |
| `blank` | ID and both slot headers each returned 32 bytes of FF. The remaining bytes are unknown. |
| `empty` | Verified Soil identity without a selectable profile. |
| `invalid`, `unsupported`, `conflict`, `multiple` | Bad data, incompatible schema, inconsistent identity or no unambiguous primary profile. |
| `valid` | A usable calibration record. Verify zone coverage, CAPDAC and fresh samples before calculating percentages. |

Valid identities expose `serial` as 16 hexadecimal digits and `hardware`
as a revision number. The selected slot can include `generation` and
`recovered: true` when its other copy is damaged. A primary `profile` includes
`substrate`, `revision`, `factory`, `mask`, `dry`, `wet` and `capdac`. Arrays
start at Z01, with null for inactive zones. See [EEPROM v1](module-eeprom.md).

On a verified SHT4x at 0x44, a separate optional `devices[].eeprom` reports
the ID page result and `a_header` / `b_header` (blank or present). Climate
does not decode Soil slots or change any offsets. Presence of a header
does not establish that a calibration is valid. Both paths are read-only.

### Runtime I²C sensor profiles

Founder .587 adds `sensor_profiles` to `GET /api/v1/sensors/descriptors`.
The object contains `ready`, `revision`, `capacity` (4), `items` and `job`.
Each item contains the portable [profile](../profiles/sensors/), its
`channel` (0–7) and its canonical `source`. The built-in driver list stays
separate. The status device inventory and exact signal references follow
the same format as built-in modules. Top-level signals, MQTT and Home
Assistant retain the existing selection of a reading per quantity.

Use the local control endpoint while paused. The paired profile requires
administrator access. Each request includes `cmd: "sensor_profile"`,
the current `boot_session_id`, `expected_revision` and an `action`.

| Action | Additional fields | Result |
| --- | --- | --- |
| `scan` | fresh positive uint32 `id` | Probe unassigned addresses in short steps. Up to 16 `found` port/address pairs, plus `truncated`. |
| `test` | fresh `id`, `channel`, `profile` | Trial reading without installation. Returns the measured `value` through the job. |
| `save` | successful test `id`, same channel and profile | Commit the tested profile within 120 seconds of trial start. |
| `remove` | exact `source` | Remove an unused profile. Unlink dependent rules, fixed climate inputs and virtual sensors first. |
| `reset` | `confirm: true` | Clear only an unreadable profile bank. A healthy bank rejects this request. |

Read the descriptors again after each command. For a scan or test, match
the job ID and revision. Wait for `busy` to become `done` or `error`.
Only one job can run at once. Never treat a command acknowledgement as a
measurement. For a write, verify the new revision and installed items.

Version 1 profiles use `model`, numeric `address`, physical `signal` and
`protocol` (`bh1750`, `tmp102`, `mcp9808` or `register`). Register profiles
also require an eight-bit `register`, `bytes` of 1 or 2, boolean `signed`,
`endian` of `be` or `le`, right `shift` below the bit width, nonzero `scale`
and `offset`. Shift first, interpret the remaining sign bit if enabled,
then multiply and add. Both numeric parameters have magnitude at most
1,000,000. The allowed physical ranges match the external input table.
The device accepts no scripts or arbitrary write sequences. See the
[walkthrough](sensor-profiles.md) for addressing and protocol limitations.

Founder .589 reports register calibration with nine significant digits.
For `test` and `save`, send identical numeric `scale` and `offset` values
rounded to float32 before JSON encoding. The dashboard uses `Math.fround`
after validating the input and compares readback at the same precision.
This avoids a one-step rounding discrepancy for short decimals such as
0.15. Keep the saved float32 values when moving profiles between devices.

The .589 dashboard can back up one to four profiles as UTF-8 JSON with
exactly three top-level fields, `format` set to `grova.i2c-profiles`,
`version` set to 1 and an `items` array. Each entry contains only `channel`
(0–7) and a v1 `profile`. Limit the file to 8,192 bytes. Duplicate fields,
duplicate port/address pairs, extra fields or any invalid entry invalidate
the entire file. The 2,048-byte single-profile format remains unchanged.
Opening a backup only previews the entries in the browser. The Core
still checks the current session, revision, test and explicit save for
each profile. There is no bulk write endpoint.

### Physical signal references

From .578, `GET /api/v1/sensors/descriptors` includes `i2c_drivers` even
on a Core with no sensors attached. Each entry describes one supported
model and 7-bit address, with its signal IDs. For example,
`{"model":"VL53L0X","address":41,"signals":["distance.mm"]}` represents
address `0x29`. A model can have several addresses. A shared probe can
identify different models at one address, such as BME280 and BMP280.
The list describes the installed firmware. Check `devices` in the status
response for the current inventory, identification and readiness.

From Founder `.208`, the selected `signals` rows, climate preview and
physical inventory use one monotonic reference time per status response.
A stale selected signal reports `quality: "STALE"` with its source and
age. Its value and the corresponding environment shorthand are null.

In `GET /api/v1/status`, use the parent `devices[].source` and the child
`devices[].signals[].id` together. For example, source `SHT4x@ch0/0x44` and
quantity `climate.temperature_c` identify one exact reading. A device whose
driver has never identified it can have an empty source. Root and mux lanes
use separate source IDs. The top-level `signals` array still reports the
selected reading per quantity and may change source independently of a rule.

Each device signal reports `quality` (`OK`, `MISSING`, `STALE` or `INVALID`),
`age_ms` and `sampled_at_ms`. The sample time is a 32-bit millisecond counter
since boot, useful for comparing readings from the same boot. A reading with no
sample has null age and sample time. Readings outside the freshness window
keep their original age and sample time but report a null `value` and
`valid: false`. From .541 a physical sample that has gone stale cannot
become fresh again when its 32-bit age wraps. If its age appears to
return to the freshness window, the cache reports `MISSING` with null
timing until a new sample succeeds. The ordinary ten-second freshness
window spans a rollover of the uptime counter.

The inventory lists currently detected devices. An absent
source may leave the inventory while existing rule bindings still reference it.

The sensor comparison panel can download a saved browser reference. In another
browser, select the same Core, sensor serial and signal, then choose the file.
The dashboard checks the current descriptor and previews the raw and reference
values. Choose **Referenz in diesem Browser merken** to store the pair locally.
The same Core may have restarted since the original capture. A changed serial,
another channel, an unsupported field, an out-of-range value or a file over
2 KiB fails validation.

### Sensor replacement

From .543 a changed SHT4x or SCD4x serial sets `binding_required: true`
on the ready device in status. The source's readings report `MISSING`.
Its entry in `GET /api/v1/sensors/descriptors` includes the current
`serial_hex`, the approved `previous_serial_hex` and `replacements_since_boot`.
The count can be zero when the replacement was already present at boot.
An unreadable identity record reports `binding_error: true` and blocks
confirmation. Check storage before retrying.

Choose **Sensor übernehmen** in the .595 detection banner or
**Sensorzuordnung prüfen** on the sensor card and compare both serials.
Main reading selections are local to this browser and Core. They do not
change the command or which rules follow the replacement.
In saved Pause, confirm the new sensor for all quantities and automations
at this position. The equivalent local `POST /api/v1/control` body is

```json
{
  "cmd": "confirm_sensor_replacement",
  "boot_session_id": "0011223344556677",
  "confirm": true,
  "source": "SHT4x@ch0/0x44",
  "previous_serial_hex": "1234ABCD",
  "serial_hex": "9ABCDEF0",
  "replacements_since_boot": 1
}
```

Copy the boot, source, both serials and count from the same current
descriptor response. MQTT cannot confirm. The command checks the live
assignment and the saved serial. A failure returns `SENSOR_BINDING` for
identity or storage errors. After success the controller stays paused and
requires a new measurement. Check calibration separately. No offset or
browser reference transfers to a different serial.

### Sensor display offsets

From Founder .458, the local sensor descriptor response also reports
`display_offsets` with `settings_ok`, `revision` and up to eight `items`.
Each saved entry contains `source`, `serial_hex`, `signal` and an integer
`offset_milli` in thousandths of a degree Celsius or humidity percentage
point. Only a matching SHT4x or SCD4x temperature or humidity reading
receives `offset_milli` and `corrected_value`. A missing, stale or invalid
reading or a correction outside −40 to 85 °C or 0 to 100 % RH has a null
corrected value. CO₂ remains available for comparison only.

In the comparison panel, remember the reviewed reference in this browser.
In saved Pause choose **Gemerkten Offset auf dem Core speichern** and
confirm the identity and offset. Refresh the panel for a new sample.
This saves a display correction on the controller. The sensor itself,
rule inputs, history, virtual calculations and MQTT readings stay unchanged.
The offset table is outside portable profiles and ZIP versions 1–9.

Local `set_sensor_offset` requires the four entry fields, current
`boot_session_id`, `expected_revision` from the descriptor table and
`confirm: true`. A nonzero change requires a fresh reading on the same
serial. Remove the previous binding by its exact key with `offset_milli: 0`
before saving a replacement on the same source and channel. Removal is
possible after disconnection. A failed verification disables the table.
Only then can `reset_sensor_offsets` clear it using the same boot, revision
and confirmation fields without an entry. Both commands require saved
Pause and no active port test.

### Virtual climate preview

`GET /api/v1/status` includes `virtual_climate` with the exact `source`,
`quality`, `age_ms` and `sampled_at_ms`. Its numeric fields are
`air_vpd_kpa`, `dew_point_c`, `absolute_humidity_g_m3`,
`saturation_vapor_pressure_kpa`, `vapor_pressure_kpa` and
`wet_bulb_estimated_c`. Each field is null
when its value is unavailable. `OK` describes the input pair and does not
guarantee a finite dew point. `input_mode` is either `auto` or `fixed`.
Read the two exact assignments from `temperature_source` and `humidity_source`.
The legacy preview field `source` is populated when both use the same sensor.
From Founder .325 the dashboard and OLED share an eight-second refresh interval
for this preview. The first valid pair and a newly selected source pair are
shown immediately. Held values retain their original `sampled_at_ms` and
their age advances. The preview checks input quality at each request and
refreshes early if the held sample reaches its freshness limit.

Local clients can submit a fixed pair or return to automatic mode through
`POST /api/v1/control`.

```json
{"cmd":"set_climate_inputs","mode":"fixed","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch1/0x44"}
```

```json
{"cmd":"set_climate_inputs","mode":"auto"}
```

New assignments must identify recognized sources that support the respective
quantity. The pair is saved together and does not enter the equipment backup.
The optional `devices[].air_vpd_kpa` field identifies a device that supports
both measurements and is null when its derived measurement is unavailable.
In a PWM fan rule, use that device's `source` and
`"signal":"climate.air_vpd_kpa"`. The rule, diagnostics and events retain
the physical source and express the value in kPa. Other output profiles
reject this quantity. `GET /api/v1/history` exposes the same source and
quantity as a `sensor` series in kPa with null gaps. See
[equations and limits](virtual-sensors.md).

From Founder .420 a conflicting storage lookup blocks export of the
affected equipment or virtual sensor configuration. Retry after a clean
reload. The optional checks for climate inputs and targets also report
a lookup conflict. Default values shown during the fault do not prove
that the defaults were saved.

### Named virtual climate sensors

Founder .555 shows the configured inputs on each named sensor card even
when a signal is stale. For leaf VPD, check the leaf probe or temperature
offset and the sensor providing vapor pressure. The dew point margin lists
the surface probe and dew point source. Measured drying potential lists
both pressure sources. The card updates these fields from status.

`GET /api/v1/status` includes `virtual_sensors` with `settings_ok`, `revision`,
`capacity` and an `items` array. Every item carries a stable numeric `id`,
`name`, `source`, `in_use`, `temperature_source`, `humidity_source`,
`quality`, `age_ms`,
`sampled_at_ms`, `air_vpd_kpa`, `dew_point_c` and
`absolute_humidity_g_m3` and `wet_bulb_estimated_c`. Unavailable values
are null. The named wet-bulb history uses `climate.wet_bulb_estimated_c` in °C.

Local clients can create, edit or remove entries with `POST /api/v1/control`.
Use the current `virtual_sensors.revision` as `expected_revision`. Omit `id`
when creating. Supply the existing ID when renaming, editing or deleting.

From Founder .412 the editor keeps a draft but disables saving and
deleting if pause_save_failed is true or the application or Pause settings
check failed. Persist Pause and refresh status before submitting the draft.
The controller still verifies the expected revision.

```json
{"cmd":"save_virtual_sensor","expected_revision":0,"name":"Zone A","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch1/0x44"}
```

```json
{"cmd":"delete_virtual_sensor","expected_revision":1,"id":1}
```

Names must be unique and fit within 39 UTF-8 bytes. New references must
identify recognized physical sources that provide the respective quantity.
An existing reference can be retained during an outage. Revisions and
assigned IDs survive restart. Treat `source` as an opaque key returned by the
controller. New entries use a random identity in the key. Earlier entries
retain their previous keys during migration. Use it with `climate.air_vpd_kpa` in
a PWM fan rule. Changes to the assigned air inputs and deletion are rejected
while `in_use` is true. A sensor directly used by a saved rule also reports
`rule_input_locks` with the boolean fields `margin`, `leaf_vpd`, `co2`,
`comparison` and `drying`. Each true field locks the corresponding input
group. A drying-potential rule locks both comparison and drying inputs.
A rename preserves the key. Missing or stale readings use the saved rule
fallback.

Named history uses the same key and exposes `climate.air_vpd_kpa`,
`climate.dew_point_c` and `climate.absolute_humidity_g_m3`. The equipment
backup records rule bindings but excludes these definitions. Restore the
definitions on the original controller before restoring equipment rules that
reference them.

`GET /api/v1/virtual-sensors/configuration` exports the scoped
`grova-virtual-climate` backup. Restore it using `POST /api/v1/control` with
`cmd: "restore_virtual_sensors"`, the current virtual settings revision as
`expected_revision`, and the exported file as `backup`. Validation precedes
durable Pause. From Founder .334, preview and restore also reject unknown fields in the backup, its sensor rows and their nested settings. A definition referenced by a rule must retain its source and
physical inputs. See [backup and recovery](history-backup.md#virtual-climate-sensor-backup).

From Founder .454 the dashboard sends `boot_session_id`, `expected_revision`
and `expected_dependency_revision` on both registry restores. For
`restore_virtual_sensors` the dependency is the equipment revision. For
`restore_equipment` it is the virtual sensor revision. Supplying this
optional unsigned 32-bit field requires a matching boot. A stale or invalid
dependency returns `RESTORE_CONTEXT` before Pause or either registry write.
The original single-revision requests remain supported.

From Founder .459 the local `restore_setting` command in saved Pause accepts
one [reviewed setting](history-backup.md#stage-a-single-restore-step).
The dashboard checks the 2 KiB `grova-restore-setting` version 1 file and
Core identity, then sends `scope`, `expected`, `value`, `boot_session_id`,
`expected_revision` (equipment), `expected_dependency_revision` (virtual
sensors) and `confirm: true`. The firmware compares the current value,
boot and both revisions before using the corresponding ordinary setter.
The only scopes are `climate_inputs`, `climate_targets`, `rtc_enabled`,
`schedule_timezone`, `saved_ota_hostname_prefix`, `display_geometry` and
`history_limit`. The file cannot name a command. An invalid precondition
returns `RESTORE_SETTING`. A remote attempt, active output test or missing
saved Pause returns `PAUSE_REQUIRED`. A failed setter retains its normal
error. Preview again after a lost reply.

From Founder .401, saving or deleting a named sensor returns `PAUSE_REQUIRED`
if the schedule intent or Rest setting is unreadable, or saving Pause failed.
Confirm Pause before retrying. Recreating a missing sensor can otherwise
restore the exact configuration associated with an old release.

Founder .277 accepts the local command `reset_virtual_sensors` with the current
`expected_revision` while operation is paused. All equipment and fan rule
bindings to named sensors must be removed first. The reset preserves other
settings and the next sensor ID. A verified empty registry accepts its current
revision without writing storage. After a lost reply, read the current registry and revision.

Since .389, changes, resets and restores compare the stored registry with
the requested bytes before updating the graph. When confirmation fails and
the previous graph remains valid, local status includes
`virtual_sensors.write_unverified: true` and `settings_ok: false`. The
revision, visible items and backup still describe the prior in-memory graph.
A new schedule release is blocked until repair or a valid reload. Review
before saving again. An explicit paused reset in this state writes an empty
registry and advances the revision even when the current list is empty.
A write may have reached storage despite an unsuccessful readback.
From Founder .424 this also applies to failed write acknowledgements
when the requested bytes are visible, the matching-size record cannot
be read or an existing record has no readable length. For equipment and
virtual sensor restores, keep operation paused and review the current
records before releasing. A clean reload can reveal the new revision.

An optional `margin` object on `save_virtual_sensor` adds the first typed
dependency. Use a physical temperature measurement and the dew point from
another named entry.

```json
{"margin":{"surface_temperature_source":"SHT4x@ch0/0x44","surface_signal":"climate.temperature_c","dew_point_source_id":2,"dew_point_signal":"climate.dew_point_c"}}
```

Omitting `margin` preserves the assignment. Use `margin: null` to remove it.
Status reports `dew_point_margin_k` and `dew_point_margin_quality`.
From Founder .546 the surface, air temperature and humidity timestamps
must all fit in the same 2000 ms window. A wider span between otherwise
valid samples gives `INVALID` and a null margin. The oldest input still
determines the age. The separate dew point remains available if its own
two inputs are usable.
The history signal is `climate.dew_point_margin_k` in K. Backups with a margin
export version 2 if no leaf VPD is configured.

An optional `leaf_vpd` object on `save_virtual_sensor` accepts one of these
two forms.

```json
{"leaf_vpd":{"mode":"measured","temperature_source":"SHT4x@ch1/0x44","temperature_signal":"climate.temperature_c"}}
```

```json
{"leaf_vpd":{"mode":"estimated","offset_k":-2}}
```

Omit the object to preserve it or send null to disable it. Status includes
the selected input configuration, `leaf_vpd_kpa` and `leaf_vpd_quality`.
History distinguishes `climate.leaf_vpd_kpa` and
`climate.leaf_vpd_estimated_kpa`. Local leaf VPD requires backup version 3 or later.

From Founder .549, either leaf temperature mode can take the air vapor
pressure from another named sensor. These examples refer to sensor 2.

```json
{"leaf_vpd":{"mode":"measured_named_air","temperature_source":"SHT4x@ch1/0x44","temperature_signal":"climate.temperature_c","vapor_pressure_source_id":2,"vapor_pressure_signal":"climate.vapor_pressure_kpa"}}
```

```json
{"leaf_vpd":{"mode":"estimated_named_air","offset_k":-2,"vapor_pressure_source_id":2,"vapor_pressure_signal":"climate.vapor_pressure_kpa"}}
```

The offset still applies to the local definition's temperature. Only
the vapor pressure changes source. An unavailable reference makes the
leaf value unavailable. The controller never substitutes local humidity.
The reference must supply vapor pressure, even when another signal also
uses kPa. All readings must fit the same 2,000 ms window. Named leaf and
dew point references share the maximum of three named levels. A saved
fan rule locks the leaf settings and the selected air source's input pair.

An optional `comparison_reference_id` on `save_virtual_sensor` selects
another named climate sensor by numeric ID. Omit the field to retain a
comparison or set it to null to remove the comparison. The server rejects
missing references and self-references. A referenced sensor's input bindings
and deletion are blocked until the comparison is removed.

Status includes `comparison_reference_id`, `temperature_difference_k`,
`temperature_difference_quality`, `humidity_difference_pp` and
`humidity_difference_quality` when configured. Values subtract reference from
local input and are independently null when the corresponding pair is invalid
or misaligned. History uses `climate.temperature_difference_k` in K and
`climate.humidity_difference_pp` in percentage points (`pp`). A backup
containing this comparison requires backup version 4 or later.

Use the optional `co2_comparison` object on `save_virtual_sensor` for a
separate physical CO₂ pair, for example:

```json
{"co2_comparison":{"source":"SCD41@ch1/0x62","reference_source":"SCD41@ch2/0x62"}}
```

Omit the object to retain the pair or send null to remove it. New bindings
must refer to known, distinct physical sources that supply CO₂. Previously
saved bindings can remain in place while their source is disconnected.
Status publishes the pair, `co2_difference_ppm` and
`co2_difference_quality`. The signed result is null when the input pair
cannot be used. History identifies the result as `climate.co2_difference_ppm`
in ppm. CO₂ comparisons require backup version 5 or later.

A named temperature and humidity comparison can also publish ventilation
drying potential. Include `drying_potential` on `save_virtual_sensor`
with one of these pressure modes:

```json
{"drying_potential":{"pressure_mode":"standard"}}
```

```json
{"drying_potential":{"pressure_mode":"measured","pressure_source":"BME280@ch5/0x76","reference_pressure_source":"BME280@ch5/0x76"}}
```

The named `comparison_reference_id` must already exist or be set in the
same request. Set `drying_potential` to null to disable it, including
when clearing that reference. The measured mode accepts two exact pressure
bindings, which may refer to the same local station-pressure source. Status
publishes the pressure configuration, `drying_potential_g_kg` and
`drying_potential_quality`. The signed result is null when any required
input is unreliable or the total sample spread exceeds two seconds.
From Founder .548 both sides use the named `climate.vapor_pressure_kpa`
value from the current refresh. Equal vapor pressures at equal station
pressure give zero. Temperature and humidity differences still use
their own independent input pairs.
History separates `climate.drying_potential_g_kg` (measured pressure) and
`climate.drying_potential_estimated_g_kg` (standard pressure), both in g/kg.
Drying potential requires backup version 6 or later. Named leaf air
references require version 7. Founder .549 restores versions 1 through 7.

Each named climate sensor's status includes a `signals` array. Every
configured quantity has an `id`, `unit`, `quality`, `value`,
`sampled_at_ms` and `age_ms`. IDs and units match history. Measured and
estimated variants use distinct IDs when the calculation depends on an
explicit estimate. Use the named sensor's stable `source` plus the quantity
`id` to identify a reading. Only `OK` has a numeric value. Missing
samples have null timestamps. Stale samples retain the timestamp of the
oldest contributing reading. Units and validity come from the same firmware
path as history. Existing flat status fields remain supported.

PWM fan automation accepts the named source key with
`climate.air_vpd_kpa`, `climate.dew_point_c` or
`climate.absolute_humidity_g_m3`. Named dew point targets and limits must
be within −40 to 60 °C. Named absolute humidity targets and limits must be
within 0 to 131 g/m³. The proportional band is bounded by the selected
quantity's range. If the named sample is unavailable, the existing rule
engine uses its configured fallback. Physical air VPD bindings can still
use supported raw sensor sources.

### Daily and weekly history

From Founder .457 local status includes `history_retention`. Its `limit`
is `live`, `daily`, `weekly` or `monthly` in order of increasing capacity.
An unreadable setting reports `settings_ok: false` and `limit: "unverified"`.
Each of `daily`, `weekly` and `monthly` is a boolean indicating actual
availability. A configured tier can be unavailable under PSRAM pressure.
MQTT status omits this object.

Local `set_history_retention` requires saved Pause, no port test, the current
`boot_session_id`, `confirm: true`, the last reported `expected_limit` and
a supported new `limit`. Only `expected_limit` can be `unverified`. A
rejected write preserves the active policy. An uncertain write disables
all aggregate tiers and reports `SETTINGS_STORAGE`. Refresh status before
deciding whether to repair. A matching verified limit needs no write.
The command never changes sampling, the live ring or automation inputs.

The live history and aggregate endpoints return HTTP 503 with
`{"error":"HISTORY_MEMORY"}` when available memory or the response size
limit prevents a complete response. The live limit is 384 KiB and the limit
per aggregate response is 192 KiB.

From .439 the live, selected sensor and aggregate JSON writers also
check a 250 ms elapsed-time budget. They service active local output
tests after each group of 16 fragments and around metadata records.
The checks are cooperative. A single formatter or allocation can extend
the elapsed time before the next check. A timed-out writer discards the
partial body and returns HTTP 503 with `{"error":"HISTORY_BUSY"}`.
The socket send budget is independent. Retry on a later poll or request
one series. The controller does not clear history on either error.

From .571 all history GETs share a single response buffer. If another
history transfer is in progress, the server replies with HTTP 503,
`{"error":"HISTORY_BUSY"}` and `Retry-After: 1` before rendering. A client
that cannot accept this busy response immediately may see a disconnect.
The dashboard serializes its history reads and retries a busy GET once
when the server supplies that one-second delay and the selection is
still current. Status polling and control requests run independently.
The `unavailable_count` for each route includes these 503 responses.

Per-series responses include a `summary` for the most recent completed 6 hours
(daily), 24 hours (weekly), or 168 hours (monthly). The active bucket is
excluded. The summary reports `window_hours`, `buckets_available`,
`buckets_expected`, `captures`, `valid`, and `complete_window`.
The response includes `samples_expected` and `samples_required`. Minimum,
maximum and sample-weighted mean require a full elapsed window and valid
readings for at least half of the expected 30-second samples.
Gaps never count as zero.

The weekly per-series response also includes `calendar_yesterday`. It is
null without a usable controller clock. Otherwise it reports the previous
local midnight boundaries as `start_epoch_s` and `end_epoch_s`, along with
`buckets_used`, `samples_valid`, `samples_expected`, `minimum`, `maximum`
and sample-weighted `mean`. The expected count follows the actual length
of the calendar day, including clock changes at daylight-saving boundaries.
Only completed buckets fully contained in the day and consistent with the
current UTC/uptime relation contribute. Statistics are null below 50%
coverage.

`calendar_yesterday.previous_day` uses the same fields for the local
calendar day before yesterday. Each day has its own expected count,
including on the transition to or from daylight saving time.
`calendar_yesterday.mean_delta` is yesterday's mean minus the previous
day's mean in the series unit. It is null if either mean is unavailable.

For `light.lux`, both days include `light_sampled_s` and
`light_sampled_lux_hours`. Each valid capture represents one nominal
30-second interval. The estimate uses the weighted mean times those
sampled hours and is null below 75% coverage. The calculation uses
only corroborated, completed buckets and does not fill gaps.

The monthly per-series response includes `calendar_last_week` with the
same coverage and statistics fields as a single calendar day. It spans
the last completed Monday-to-Monday week in the controller's local time.
Only completed hourly buckets entirely within that week and consistent
with the controller clock count. Expected samples follow the actual
length of the week. The report is null without usable controller time.

The same response includes `calendar_last_month` for the last completed
local month, from the first day at midnight to the start of the next month.
Calendar reports include `buckets_expected`, the number of full bucket
intervals in the period, and `buckets_retained`, the number of those
complete intervals still present in the ring according to the current
clock and uptime. Retained intervals can be empty or lack corroborated
clock evidence. `buckets_used` counts the retained intervals with
qualifying clock evidence. Sample coverage uses the full period length
even when the rolling history retains only part of the month.

`GET /api/v1/history/monthly` uses the same catalog and per-series contract,
with up to 720 hourly buckets.

From `.190`, the dashboard's diagram range selects the live series or
the daily, weekly and monthly mean buckets. A comparison uses the same
tier and matches the primary timeline by bucket uptime. Missing values
remain gaps. The chart preserves the rolling limit of 30 days and
shows only data retained since boot.

`GET /api/v1/history/daily` and `GET /api/v1/history/weekly` list the
series retained in the respective tiers. Each entry contains `source`,
`signal`, `unit` and `kind`. An unallocated tier reports `available:false`.
The other tiers remain independently usable.

Add `?source=<source>&signal=<signal>` to either endpoint to request
one series. The daily response has up to 288 five-minute buckets and
the weekly response up to 336 half-hour buckets. Each bucket has `uptime_ms`,
`epoch_s`, `time_consistent`, `captures`, `valid`, `minimum`, `maximum`
and `mean`.
`captures` counts raw history capture opportunities in the bucket.
Use `captures - valid` for observations without a usable value. A missing
bucket has null statistics. The newest bucket is still accumulating samples.
UTC labels are optional, and uptime defines the bucket boundaries independently
of RTC changes. `time_consistent` is true for a bucket with at least one
capture when every capture had valid controller time and its inferred bucket
start agrees with the first capture to within one second. An empty bucket,
late clock synchronization or a clock step within a bucket yields false.
From Founder .495 the table, chart and both CSV downloads use a bucket's
UTC timestamp only with explicit clock consistency. Uptime remains usable.
The browser checks returned units, tier, ordering, count limits and statistics
before displaying a new series. Duplicate bucket starts and values outside
the recorded minimum and maximum invalidate the response. A failed refresh
can retain the last chart with a warning. The period table clears its download.
Use the flag together with the UTC and uptime sequence when assigning
buckets to calendar periods. All tiers reset on reboot. The aggregate tiers each
limit stored series to 64, with cumulative dropped observations in
`omitted_samples`. Means weight each valid raw capture equally.
Invalid selection parameters return 400, a missing series 404 and an
unavailable recorder 503 on a series query.

For a selected temperature series the weekly route also returns
`temperature_reference`. The anchor is the beginning of the current retained
30-minute interval. Up to six previous days can still hold the matching
interval. Each must have at least 48 valid captures out of 60 expected and
its UTC start must match the anchor minus whole days to within one second.
At least three days qualify before their equally weighted means produce
`reference_c`. The response includes the qualified-day count, coverage
score (count divided by six) and reason. An unconfirmed current clock or a
restart with insufficient history withholds the reference. The calculation
uses at most six existing bucket lookups and allocates no new history tier.
It describes capture coverage and cannot identify a sensor replaced at the
same source. The host archive method additionally checks measured sample
ages and coverage within each five-minute bin.

### History window summary

For `light.lux`, the summary adds `light_exposure` with `observed_s`,
`unknown_s`, and `lux_hours`. The value integrates adjacent valid captures
using linear interpolation and excludes gaps without extrapolation.
It is null when less than half the requested window is covered or the
recorder is stale. This measures illuminance exposure in lx·h.
Founder .323 also returns `light_exposure.latest_lux`, the last capture
for that exact source in lx. Darkness gives zero. Missing, negative or
nonfinite readings and a stale recorder give null. A valid latest capture
can be available before enough samples exist for an exposure integral.
With the optional `light_threshold_lux` parameter, the same object also
reports `threshold_lux`, `at_or_above_s`, and `below_s`. Equality counts
toward the upper category. The threshold must be finite and nonnegative and
is only valid for `light.lux`. The two durations sum to observed time.
With a positive threshold, `transitions` counts windows of four
contiguous captures checked for sustained changes. It requires two
readings on either side of the threshold and at least 5% away from it.
When found, `latest` contains the first new-state capture's
`uptime_ms`, `direction`, `before_lux` and `after_lux`.


On .317 an optional `filter_samples=3` or `filter_samples=5` adds
`trailing_filter` with the requested sample count, latest raw capture and
trailing median. The filter width counts captures independently of the summary
window in minutes. The controller returns null for unavailable values and
rejects other nonempty widths with HTTP 400.

`GET /api/v1/history/summary?source=<source>&signal=<signal>&minutes=15`
returns a summary for one retained series. Use the exact source and signal
from the history response. Valid windows are 1, 5, 15, 30 or 60 minutes. The
response includes `source`, `signal`, `unit`, `window_min`,
`samples_valid`, `samples_expected`, `complete_window`, `current`,
`latest_uptime_ms`, `minimum`, `maximum`, `mean`, `median`,
`standard_deviation`, `change`, `change_span_s`, `rate_per_minute` and
`trend_per_minute`. The median is the middle valid sample
or the average of the middle two. Standard deviation uses the population
definition (divisor equals the number of valid points) and the series unit.

On Founder .319 and newer, add `identity=1` to the summary request to include
`capture.cube_id` and `capture.boot_session_id`. Use this when saving a
prospective estimate for later comparison with identified history. The default
summary omits the identity envelope.

The window ends at the newest capture and uses monotonic uptime. The
expected point count is one per 30 seconds. A point exactly at the start
boundary belongs to the previous window. A one-hour window expects at most
120 points, matching the RAM ring. Statistics require at least 80% valid points and coverage of
the window within one recording interval. A newest capture at least 60
seconds old makes all statistics unavailable. Signed `change` additionally
requires a valid newest point and a valid point within one interval of the
window start. The change span is the elapsed time between those two points.
The rate expresses that same signed change per minute using the measured
elapsed time. Unavailable results are null. Invalid selections return 400,
and series absent from the retained history return 404.

`POST /api/v1/history/recipe` accepts a JSON recipe up to 8192 bytes.
It returns the result name, unit, controller/boot identity, capture uptimes
and derived values in chronological order. An unavailable input sample yields
null. Unknown sources, malformed expressions and incompatible units return
HTTP 400. A zero divisor or out-of-range calculation returns HTTP 400 with
the affected uptime. Oversized bodies return HTTP 413. The read-only preview
uses the same schema as the [offline evaluator](software-validation.md#typed-virtual-signal-recipes).

From Founder .546, recipes accept `climate.humidity_difference_pp` in
`pp` and both `climate.drying_potential_g_kg` and
`climate.drying_potential_estimated_g_kg` in `g/kg`. Use the exact
source from history. Percentage points and percent are distinct units.
The mixing ratio in g/kg and absolute humidity in g/m³ are also distinct.

Founder .341 also accepts schema-2 recipes. Add `"median_samples": 3` or
`5` to a source/signal node to use the trailing median as an operand.
All readings in the window must be finite and adjacent captures must be
at most 45 seconds apart. The first two or four values and any window
crossing a gap return null. The result retains the source unit. References
can reuse a named median definition. The response uses schema 1 for both
recipe versions.

Founder .348 accepts schema 3. An exact series node may use one of
`min_samples`, `max_samples`, `mean_samples`, `stddev_samples` or
`median_samples`, with width 3 or 5. Each result uses the complete trailing
window, including the current capture, with the same null and gap rules.
The mean weights each capture equally. Standard deviation uses the population
divisor (3 or 5); a spread of Celsius readings is expressed in kelvins.
Other results keep the source unit. For example, a schema-3 definition
`{"source":"SHT4x@ch0/0x44","signal":"climate.temperature_c","max_samples":5}`
returns the warmest of the last five consecutive measured values. The output
still uses schema 1.

`POST /api/v1/history/pid` accepts one strict JSON object up to 1,024 bytes.
Supply the exact live sensor `source` and `signal`, integer `minutes` (1–60),
`direction` (`raise` or `lower` describes the effect of increasing output),
`target` (absolute value at most 1,000,000 in sensor units), `kp`, `ki`,
`kd` (0–10,000 with Kp or Ki positive), `filter_s` (0–600),
`min_percent` < `max_percent` within 0–100, `initial_percent` within
those limits and `rate_pct_s` above zero up to 100. Gains use percentage
points per sensor unit and seconds. No output or command fields are allowed.

The reply identifies the Core, boot and requested series with
`simulation: true`, aligned `uptimes_ms` and `percent` arrays, counts of
missing outputs (`gaps`), segment starts (`tracked`) and steps clamped by
limits or anti-windup (`limited`). Missing points are JSON null. Unknown or
empty series return 404, invalid parameters 400 and oversized requests 413.
See [PID preview](history-backup.md#pid-preview) for timing and assumptions.

`POST /api/v1/history/climate-score` evaluates one to three distinct
retained climate series over the same recent window. Send a JSON object
with `window_min` (1, 5, 15, 30 or 60) and a `components` array. Each
component needs `source` and `signal` from history, finite inclusive
`lower` and `upper` bounds in the series unit, and an integer `weight`
from 1 to 100. The JSON body is limited to 2 KiB.

The response includes `score_percent`, `window_min`, `latest_uptime_ms`,
`current`, `minimum_coverage_percent` and `components`. Each component
includes its input values, `unit`, `weight_percent`, `coverage_percent`,
`observed_s`, `inside_s`, `in_range_percent`, `points` and a `reason`.
The weight is normalized against the total. Points are the fraction of
observed time inside the target range multiplied by the normalized weight
in percent. A missing series, stale recorder or less than 75% coverage on
any component leaves the total score null. A valid selection with
insufficient data returns HTTP 200 and the available details.
Malformed selections return HTTP 400 and oversized requests return
HTTP 413. The preview changes no stored settings or outputs.

`trend_per_minute` is the least-squares slope through all valid captures at
their measured uptimes, in the series unit per minute. It uses the same
freshness, coverage and endpoint requirements as `change` and needs at least
three valid points. A regular one-minute window has two points, so its linear
trend is null. A flat fitted trend is zero.

For a five-minute air temperature window, the response also has
`temperature_estimate` with `ahead_s: 300` and a `value` in the series unit.
The estimate is relative to the latest capture. It uses the linear fit and
requires a current window with ten valid captures, gaps of at most 45
seconds and residuals of at most 0.25 °C. The extrapolated change may be at
most 1.5 °C. The value is null whenever these conditions fail.

For a sensor series, the optional positive, finite `spike_delta` parameter
enables an isolated-spike check in the series unit. The `spikes` object
reports `minimum_delta`, `checked`, `count` and `latest`. The latest finding
contains `uptime_ms`, `value` and the interpolated `baseline`, or is null
when there is no finding. A stale recorder reports zero checked points.
Each candidate needs two valid captures on either side within the selected
window, with adjacent captures at most 45 seconds apart. The middle reading
must deviate from its interpolated baseline by more than both the configured
delta and three times the largest difference between the two immediate
neighbors or either of the outer pairs.

Optional query parameters `lower` and `upper` select a target range in
the series unit. Pass both as finite decimal numbers with `lower <= upper`.
The response adds a `target` object with the bounds and `inside_s`,
`outside_s` and `unknown_s`. Between consecutive valid captures no
more than 45 seconds apart, GROVA estimates the crossing times by linear
interpolation and clips the result to the requested window. Missing
captures, longer intervals and time before the oldest retained sample
remain unknown. A stale recorder reports the full window as unknown.
These durations form a partition of the requested window even when the
basic statistics have not reached their sample threshold.

### Founder MQTT virtual climate signals

When MQTT is configured, the controller publishes a complete snapshot on
`grova/v1/cubes/<id>/virtual-signals` approximately every 10 seconds at
QoS 0 without retention. From `.187`, this snapshot uses the loop pass
after the periodic status attempt. The payload is capped at 16 KiB. Each entry
contains its stable `source`, display `name` and the same `signals`
array as HTTP status. For example:

```json
{"version":1,"settings_ok":true,"revision":3,"items":[{"source":"virtual/12AB34CD56EF7890/1","name":"Inside","signals":[{"id":"climate.air_vpd_kpa","unit":"kPa","quality":"OK","value":1.17,"sampled_at_ms":6500,"age_ms":100}]}]}
```

The `items` list is authoritative when `settings_ok` is true. After a
deletion, the next snapshot omits that sensor. An empty healthy list means
no named sensors; `settings_ok:false` means the definitions cannot be
read. Timestamps are relative to the controller's current boot. Subscribe
to the controller's existing `availability` topic for connectivity and
treat old snapshots as stale. Existing `telemetry`, `command` and `ack`
subscriptions continue to work.

### Reset and memory diagnostics

`firmware_elf_sha256` identifies the running application's ELF file using
the 32-byte ELF digest in the running ESP32 application descriptor, encoded
as 64 lowercase hexadecimal digits. The field is omitted when the descriptor
is unavailable.
The System view and diagnostics download include the full fingerprint when
the status supplies a valid value.

From Founder .467, local status reports `oled_language` as `en` or `de`
independently of the `display` geometry. Check `oled_present` separately.
The browser guide has its own local language preference.

From Founder .474, the local System diagnostics show boot occupancy,
the running image digest separately from the ELF digest, and the slot
and application states. Only a valid SDK state and an explicit
`accepted` on a known slot show application acceptance. A subsequent
normal boot may lack this marker. The view reports the number of saved
records and warns about unsaved phase time and meter totals. It removes
these rows on connection loss. The support download retains the ELF
field and excludes the image digest, NVS counts and local records.
Use the [paired receipts](board-bringup.md#board-1-ota-handoff-from-founder-451)
to check the new boot, selected binary, configuration and Pause.

From Founder .482 open **Einstellungen → Erweitert → Diagnose &
Ausgangstests** and choose **Deutsch** or **English** for the boot and
update section. This browser preference applies to the reset cause,
slot and application checks, memory occupancy, local progress and failed
transfer details. The event log and OLED keep their own settings. If a
status reports no phase plan but includes running or saved time, the
view marks progress as unverifiable. Losing the connection removes the
boot readings until a fresh response arrives.

From Founder .470, local `boot_nvs` holds aggregate SDK counters for
the default settings partition sampled before Rest initialization.
`total_entries`, `used_entries`, `free_entries` and `namespace_count`
remain fixed within the boot. The object is null after a failed or
inconsistent read and absent from MQTT status. Capture it with
`check_ota.py --require-boot-nvs` alongside the boot ID and ELF.
Occupancy can change between boots. The counters are diagnostic only.

From Founder .466, the local status includes `local_records` for
`profile_phase`, `sensor_offsets` and `usage_meters`. Founder .588 adds
`sensor_profiles`. Each pair of unsigned 32-bit values contains the saved
revision and its storage checksum. The offline update check compares
every preflight pair. An upgrade from a three-record version cannot
establish profile continuity. The result includes `sensor_profiles_matched`
only when both records were available and identical. Missing records
yield `[0,0]`. An unreadable or unverified record yields null and prevents a positive OTA check. Only the saved
phase position, plan and elapsed time enter the phase checksum. Time
since the last save, live meter deltas and armed states are excluded.
These checksums detect storage changes. They provide no authentication
and cannot reconstruct a record.

Founder .484 adds `pump_records` to local status only. The entries
`manual_events`, `scheduled_runs` and `pump_budget` each contain a
schema and the unsigned 32-bit checksum of the last verified record.
Manual starts and budgets use schema 1, scheduled runs use 2 or 3.
Schema 3 reports the checksum covering the displaced port guards as
well as the slot records. An unused journal is `[0,0]` and an unavailable
one is null. The status reads cached evidence without an extra storage
access. The pairs omit names, timestamps and event IDs. They cannot
restore the protections and are excluded from the configuration ZIP.

From Founder .487 the boot diagnostics show each pump journal's schema
or unused state in German and English. Schema 3 prompts the operator to
check both the update and recovery images. An invalid or unreadable
record suppresses the schema summary. Older status responses without
`pump_records` omit this section. Checksums stay out of the display and
the support export.

`check_ota.py --require-saved-progress` compares live and saved
phase time and meter totals under Pause, including the phase's
subsecond `unsaved` flag. It requires readable matching revisions and
usable assignments for each meter. The receipt contains a limited
`local_progress` object with counts, arming state and totals. It omits
profile names and rates. If either handoff receipt includes it, both
must include it and the reboot must leave the phase and meters disarmed.
The effective `oled_language` is compared whenever present at preflight.
An English fallback alone cannot establish language record integrity.

From Founder .460, `firmware_image_sha256` is the SDK-verified SHA-256
of the running app content up to the appended digest. The controller
reads it once at startup. The field is null on failure. For the same
standalone file, `check_ota.py --application` compares this observation
with the verified final 32 bytes. Its separate `application_sha256` covers
the entire local file including that footer. Add `--require-running-image`
to reject older status without the observation. A digest check does not
authenticate the publisher.

Only the optional .538 signed qualification profile reports
`ota_publisher_ed25519`. Its 64 lowercase hexadecimal characters
encode the public key pinned in the running firmware. It is public
configuration, independent of `firmware_image_sha256`. A reported key
alone cannot establish the source of the running application. On this
profile the failed transfer byte counts include the 64-byte signature.
Use the [standalone files for offline comparisons](architecture.md#signed-founder-qualification-profile).

`boot_session_id` contains 16 lowercase hexadecimal digits generated
at boot. It stays constant across status reads during that boot and is
omitted from the System diagnostics download.
The soak recorder checks this identifier when available and aborts
if it changes or disappears. Older firmware continues to use the
recorded uptime checks.
The recorder requires a nonempty controller ID and accepts uptime
only as a nonnegative integer.

Status includes `firmware_ota.running_slot` when the running image is in
`ota_0` or `ota_1`. `firmware_ota.state` reports the SDK's boot metadata as
`new`, `pending_verify`, `valid`, `invalid`, `aborted` or `undefined`.
`not_recorded` means the SDK found no metadata for that slot. `unavailable`
means it returned a different error or an unknown state. The SDK state
describes boot metadata. When Founder handles a pending image, the separate
`firmware_ota.acceptance` field reports `pending`, `accepted`,
`state_unavailable`, `safety_failed` or `confirmation_failed`. Normal boots
omit that field. Acceptance failures retain Pause and the driver inhibit
and report the `OTA_BOOT` software warning.

From .593 a pending image also leaves a top-level `update_self_test`
record in local status for this boot. Its Boolean fields cover image
readability (`image`), the startup interlock (`pause`), loaded settings
(`settings`), output initialization (`drivers`), and reported idle
outputs and fans with no active tests or timed runs (`idle`). Both fan
drivers must report zero raw PWM duty even if the display rounds a
nonzero value down to zero percent.
`confirmed` requires successful confirmation and readback of the running
slot. The record captures driver state before acceptance, never electrical
measurements. A later manual release leaves it unchanged. Absence means
this startup did not evaluate a pending image.

From .536, `ota_ready` stays false while acceptance is pending or has
failed. The station can still be connected. A subsequent SDK state of
`valid` alone cannot reopen OTA after failed boot confirmation.
From Founder .455 a pending image needs both an SDK acknowledgement and
an immediate `valid` state read from the running slot. Inconclusive readback
reports `confirmation_failed` even if a later query can read `valid`.
From .511 an unsupported running partition at boot gives
`state_unavailable` with no slot or SDK state and a null image digest.
The controller inhibits outputs and keeps Pause across restart.

From .542 the optional top-level `ota_rollback` describes the current boot.
An ordinary boot omits it. Keep this field separate from `ota_last_error`
and the running application's `firmware_ota.acceptance`.

| Value | Meaning |
| --- | --- |
| `returned` | The previous application matched the [handoff](architecture.md#founder-ota-return) and the SDK slot states agree. It started in Pause. Check current operation separately after manual release. |
| `unavailable` | The failed start lacks a verified fallback or the return could not be verified. Outputs stay inhibited. |
| `request_failed` | The SDK rollback call returned to the rejected application. Outputs stay inhibited. |

The field alone cannot establish a physical rollback. Compare the original
and recovered application digests, settings and observed output states.

`ota_last_error` reports the cause of the latest OTA failure for this boot.
Transport values are `AUTH`, `BEGIN`, `CONNECT`, `RECEIVE`, `END` and `UNKNOWN`.
From .440 a local refusal at transfer start can also report `PAUSE`
when Pause persistence or equipment storage failed, or `TARGET` for
a non-application command that reached the callback. Both refuse the
payload and omit `ota_last_failed_transfer`. The System panel displays
the reason. An earlier framework rejection can still report `BEGIN`.
From .442 `IMAGE` means that the announced size was refused before the
payload or the staged application identity could not be confirmed.
From .511 this includes an unsupported target before receiving data
or a changed partition assignment at the final check. The
former omits byte counts. The latter reports the full transfer length
even though activation was stopped. No intermediate count is valid for
this phase. Verify the standalone image and the intended target before
retrying. The error alone cannot distinguish bad metadata from a failed
partition read. From .452 it also covers a refused version or
[channel switch](architecture.md#founder-ota-channel-selection). Check
the target label and USB selection before considering another attempt.
The field is absent before the first error. If OTA had already started,
Pause and the output inhibit remain in effect after an error. The error
record leaves transport readiness and boot acceptance fields independent.
From Founder `.244`, `ota_failure_count` is the number of ArduinoOTA
error callbacks since boot, including repeated errors in the same phase.
The unsigned counter saturates at its maximum.
After a failed TCP connection, ArduinoOTA reports `CONNECT` and then
`END` when closing the unwritten update. Both callbacks count. From .535
the second callback preserves `CONNECT` and the announced size with zero
bytes written, or the local refusal if the controller already rejected
the transfer. The progress stream reports one failure. A later attempt
records its own error and byte counts.
The OTA checker validates the error and counter on every read. A present count must
be an unsigned 32-bit integer and must be positive exactly when a known
error phase is present. Older status can omit the count. Absent optional
failure fields must be omitted, not encoded as JSON null.
From .363, `chip_revision` reports the SDK’s full ESP32-S3 silicon revision as major × 100 + minor. The OTA checker includes it in the receipt. The offline release selector checks the selected image’s revision limits when given this receipt. For older receipts, an independently observed revision can be supplied with `--chip-revision` to the release selector or the standalone image verifier.

From .353, local status includes `ota_last_failed_transfer` when ArduinoOTA
reported byte progress for the latest failed transfer. `written_bytes` comes
from the update writer and `total_bytes` is the announced size. Zero bytes
distinguish a started transfer without a write, and a full count can precede
an end-validation error. Authentication and begin errors clear previous byte
evidence. The ArduinoOTA connection attempt precedes all payload writes.
The checker and the .499 System panel reject any positive byte count for
`CONNECT`. Only `RECEIVE` and `END` can supply a partial write for a
local candidate comparison. The values are volatile. From .359, the local System panel shows these counts
for the latest failed transfer whenever both are available. For an approved interruption test,
`check_ota.py --require-partial-ota-transfer` checks that the failed write
advanced beyond zero and stopped short of its declared size. Combine with
`--expect-boot-session`, `--after-ota-failure-count` and `--expect-ota-error`
to tie the observation to one test.

From .497 the local panel checks failure count, phase and byte progress
together. Inconsistent fields suppress the byte display and produce a
diagnostic in the selected language. A legacy phase without a count
can still be shown on its own. The current slot and boot confirmation
are assessed separately. A receipt-only `sdk_only` marker in live status
or a reported acceptance without a valid slot leaves confirmation unknown.

**Founder OTA progress**

From .451, select **System → Erweitert → OTA-Übertragung beobachten →
Anzeige starten** before starting the transfer separately. The progress
button opens a read-only connection. Closing it ends only the observation.
Regular status polling may time out while ArduinoOTA owns the main loop.

From .509 the boot language selector under **Diagnose & Ausgangstests**
also controls this monitor. It translates the instructions, controls,
progress label and current result in place. Switching between German
and English reformats the counters and keeps the same stream open.
The numeric counts on the wire are unchanged.

`GET /api/v1/ota/progress` needs a matching `X-GROVA-Core` header.
A mismatched or missing ID returns 409. The setup interface and
foreign browser origins get 403. A second client or unavailable OTA
service gets 503. HTTP 200 starts a close-delimited
`application/x-ndjson` stream lasting up to 120 seconds.

~~~jsonl
{"state":"ready","boot":"0123456789abcdef"}
{"state":"progress","written":0,"total":1907760}
{"state":"progress","written":1907760,"total":1907760}
{"state":"finished","written":1907760,"total":1907760}
~~~

Check the boot ID against the current status. The writer emits an initial
count and at most one sample per ten-percent band. A transfer may skip
bands. A final `failed` record may arrive before the first byte or after the
full count. Only `finished` reports a successful transfer callback. Neither
the byte count nor that callback verifies the next boot. Check the new
boot ID, version, ELF, accepted slot and Pause with the existing postflight
procedure. A truncated stream gives no final result.

The .522 monitor accepts two fields in the initial record and three
in subsequent records. Duplicate fields, repeated progress in the same
ten-percent band, changing totals, backward byte counts and extra data
already buffered after a terminal record interrupt the display. A
failure before any progress uses zero for both counts. After the first
progress record the failure count can be ahead of the displayed band
and can reach the declared size.

**Founder station addresses**

From .449, `POST /api/v1/wifi/address` uses the existing setup key,
same-origin rules and URL-encoded form limit. Use the station's
literal IPv4 HTTP origin. Direct mode, the setup AP and a hostname
in place of the IP are ineligible. Use confirmed Pause with no
output test. For each form set `device` to the exact `setup_ssid`
from `GET /api/v1/wifi`. The setup key stays in the request header.

| Action | Other form fields besides `action` and `device` | Expected result |
| --- | --- | --- |
| `try` | `ip`, `gateway`, `mask`, `dns` in dotted decimal | HTTP 202 queues a two-minute trial |
| `confirm` | `trial` equal to the active `address_trial` | HTTP 200 after verified storage |
| `dhcp` | `confirm=1` | HTTP 202 after saving DHCP, before acquiring a lease |

Use an unused address outside the DHCP pool. The private subnet
must exclude 192.168.4.0/24. The gateway must be a different
usable address in that subnet. The controller does not verify
address ownership or connectivity to a gateway or DNS server.

The station status includes `static_saved` and `address_settings_ok`.
From .450 it also reports `address_available` for a new trial and
`address_remaining_s` during a trial, rounded up to whole seconds.
During a trial, read `address_trial` and `address_ready` from the
new address. Confirm only after checking the device identity. The
trial ID distinguishes attempts. It grants no access by itself.
The new address must be stable for two seconds. The controller
stops OTA and blocks other setup changes during the trial. On
timeout it attempts to restore the previous settings. Following
an uncertain write or missing acknowledgement, check status on
the controller before attempting further changes.

**Local reset scopes**

From .447 the dashboard sends the current `boot_session_id` and
Boolean `confirm: true` for each approved reset or repair. Canceling
the prompt sends no command. Each request addresses one scope.
Additional scope fields or a non-affirmative confirmation fail
with `RESET_SCOPE`. A supplied confirmation requires a boot ID.
The server validates every supplied boot ID.
The five older commands below continue to accept their original
request shapes, including their existing boot requirements.
The common optional `cmd_id` and `expires_at_s` fields remain available.

| Local command | Scope parameter | Effect |
| --- | --- | --- |
| `reset_dashboard_layout` | `expected_layout_revision` | Shared layout defaults |
| `reset_virtual_sensors` | `expected_revision` of the sensor registry | Remove unbound named sensors |
| `reset_climate_targets` | `expected_targets` containing only `temperature_c` and `humidity_pct` | Restore 23 °C and 65% |
| `repair_fan_policy` | `fan` | Restore one failed fan policy |
| `repair_pump_budget` | `expected_revision` of the equipment | Recover or conservatively reserve the daily budget |

The individual Pause, binding and storage requirements still apply.
Check status after each operation. Separate commands commit independently.
A failed second reset leaves the first one in effect.

From .444, local `reset_equipment` requires `confirm` set to Boolean true,
the current `boot_session_id` and the current `equipment_revision` as
`expected_revision`. Only the normal optional command ID and expiry
fields can accompany these values. Confirm Pause first. An intervening
operation change during HTTP reception, an active output test or an
unhealthy equipment store blocks the reset. MQTT cannot invoke it.

A successful reset advances the revision once and leaves both PWM ports
disabled. It clears the equipment assignments and their schedules and rules,
including fan rules. It retains pump journals and reservations, fan device
limits, virtual sensors, clock, network and other independent settings.
Export a backup before clearing assignments that you intend to restore.
After a missing reply, check the current boot, configuration and revision
before taking further action. A readback fault requires storage recovery
in Pause. Reassigning a pump cannot refund an earlier reservation.

The local `reset_climate_targets` command requires Pause (no pending release from .404), the current `boot_session_id` and `expected_targets` with both current numeric values. It writes the default 23 °C and 65% through the existing checked target store.

A damaged saved Pause flag blocks release and sets `settings_checks.pause` to false. Explicitly saving Pause repairs the record. After a successful repair, operation requires a separate release.

An invalid saved RTC enable flag leaves calendar use disabled and sets `settings_checks.clock` to false. Saving the RTC setting explicitly repairs the flag. A missing flag retains the first-boot default.

The `uptime_s` field uses the monotonic 64-bit timer and continues past the
32-bit millisecond rollover. It resets after reboot.

`GET /api/v1/status` includes `reset_reason` for the last boot. Values include
`POWER_ON`, `EXTERNAL`, `SOFTWARE`, `PANIC`, `INTERRUPT_WATCHDOG`,
`TASK_WATCHDOG`, `WATCHDOG`, `DEEP_SLEEP`, `BROWNOUT`, `SDIO`, and
`UNKNOWN`. On ESP32, `minimum_free_heap` reports the lowest free internal
heap since boot, in bytes. `free_heap` reports the current measurement. The System view displays the reset reason and both heap values.
The volatile event log includes the same code on the `BOOT` entry.
`largest_free_heap_block` reports the largest contiguous free internal heap block
in bytes. The System view also displays this value and the controller uptime.

`minimum_free_loop_stack` reports the smallest amount of free stack space
recorded by the Founder Arduino loop task since it started, in bytes.
The System view and diagnostics download include this field when present.

When PSRAM is initialized, `free_psram`, `minimum_free_psram` and
`largest_free_psram_block` report current free bytes, the low-water mark
since boot and the largest contiguous free block. The fields are omitted
when `psram_bytes` is zero. The System view and diagnostics download include
the measurements when available.

From Founder .591, local status includes `system_monitor`. It adds no MQTT
fields. The dashboard reads this object from its existing status poll.

| Field | Meaning |
| --- | --- |
| `sample_id` | Unsigned 32-bit measurement window counter within the current boot. Multiple requests can return the same window. |
| `sample_ms`, `sample_age_ms` | Duration of the completed window and elapsed time since it closed, in milliseconds. |
| `cpu_pct` | Two integer estimates in core order. Each is the rounded percentage of samples outside the idle task, or `null` if unavailable. Interrupt time is not measured separately. |
| `loop_peak_us` | Longest completed loop body in that window. Excludes the usual delay, like `loop_timing.last_us`. |
| `chip_c` | Internal chip temperature in °C, sampled separately every five seconds. A failed, out-of-range or over-ten-second-old reading returns `null`. |
| `heap_bytes` | Total allocated plus free bytes in the internal heap. Use the same response's `free_heap` to calculate usage. |
| `slot_bytes`, `app_bytes` | Valid running OTA partition capacity and boot-time application length. Omitted if unknown. The latter requires a verified running image and valid metadata. |

The sampler uses a 3,917 µs timer period. Windows close on the first loop
completion after three seconds. If the timer fails or fewer than roughly
half the expected samples arrive for a core, that core reports `null`.
Before the first complete window or when window duration or age exceeds six
seconds, window fields are `null` and `cpu_pct` is `[null, null]`. The chip
reading and memory data remain independent. Browser request latency includes
transport and JSON decoding. [Dashboard behaviour and limits](system-monitor.md)

The optional `history_storage` object on `GET /api/v1/diagnostics/memory`
reports the fixed live ring size and requested PSRAM object budget in bytes.
The sample-age, daily, weekly and monthly fields each give the size of the
allocated object, or zero if unavailable. Allocator bookkeeping, JSON
response buffers, trend caches and other subsystems are outside these
counts. Record the `memory_blocks` snapshot route to compare the reserved
object bytes against the budget over time. Earlier recordings have no
allocation evidence. The replay reports the number of measured and fully
allocated snapshots and the largest observed shortfall.

The System view can download `grova-diagnose.json` from the current status
snapshot. The file uses the `grova-diagnostics` format (version 1) and has a 4,096-byte
UTF-8 limit. It contains selected firmware and hardware metadata, health
flags, nonnegative integer counters and connection indicators. The export
accepts only recognized status identifiers, Founder development or numeric
release versions, and the firmware compiler's date and time formats.
Founder .286 includes optional `commanded_usage_since_boot` entries keyed by physical port, each containing nonnegative safe integer `on_ms` and unsigned 32-bit `starts`. Older producers may supply only fan counters or none. A repeated auxiliary port ID suppresses that entry. Missing or malformed scalar values are omitted. It excludes controller
identity, network details, credentials, configuration, sensor values and
event payloads.

From Founder .505 the diagnostics download omits a port reporting
positive cumulative time without a start. System and the download
also withhold timer results if supplied digital counters are ambiguous
or inconsistent, or if expirations exceed the corresponding starts.
An aggregate-only timer can be compared to the sum of starts when
all three digital counters are present. Older snapshots without usage
retain the timer checks available from their own fields.

#### Export scope

| Destination | Data included |
| --- | --- |
| Local equipment and virtual sensor backups | Configured names, bindings and limits needed for restoration. The virtual sensor file includes the originating controller suffix and stable virtual source identifiers. |
| Local history, signals, dashboard and events | Selected measurements, layout, configured names or event source identifiers as applicable. These files can identify an installation. |
| Shareable System diagnostics | Versioned, bounded health fields and counters as described above. |
| MQTT status and virtual signals | Operational telemetry and identifiers needed to address the controller and its sources. Local broker settings and the controller IP are omitted. |
| MQTT command acknowledgment | Founder .259 constructs the reply from the actual outcome, a text message, an optional text error code and the validated command ID. Additional local response fields stay local. |

WLAN and MQTT passwords and the setup key belong to their configuration
stores. Each export serializes its own data model. A name or note entered
by the operator remains visible wherever that field is part of the format.

From Founder .256, local status and MQTT status carry `active_faults`.
This array contains up to six codes, in priority order: `OTA_BOOT`,
`PAUSE_SAVE_FAILED`, `RESUME_FAILED`, `SETTINGS`, `OUTPUT_INIT` and
`FAN_FAULT`. The first active code is the existing `warning` value.
A healthy controller reports an empty array and `warning:"OK"`. Optional
device presence and optional settings have their own status fields.
`task_count` reports the current number of FreeRTOS tasks. No task names
or stack contents are included. From Founder .328, System and the 4 KiB
diagnostics download include this count when it is a positive uint32.
Snapshots from older builds can omit the field.

`GET /api/v1/status` also reports `settings_checks` booleans for application,
equipment, pause, clock, fan and Wi-Fi configuration. Founder .588 adds
`settings_checks.sensor_profiles`. An unreadable profile table blocks
release and keeps `settings_ok` and `healthy` false. The local confirmed
reset remains available in Pause. An absent table passes as empty.
These checks contribute to `settings_ok`. Clock and Wi-Fi storage
readiness are independent of the current clock synchronization and
Wi-Fi connection.
On Founder .434, the first member of newly stored equipment JSON is
`_fnv1`, an eight-digit lowercase FNV-1a checksum of the exact remaining
object including its opening brace. The two derived fan readiness flags
are omitted from storage. The 12,288-byte limit, portable schema and
release fingerprint are unchanged. Legacy records use the existing
validation until the next successful save or schedule baseline write.
A damaged record holds Pause and leaves the outputs unassigned. Review
and save the assignment in Pause before a separate release. The checksum
detects accidental damage and provides no authentication.

<a id="equipment-storage-diagnostics"></a>

From .435, local status includes `equipment_storage_checks` on equipment
or pump budget faults. The System panel and the diagnostic download
recognize five boolean fields. A missing field gives no individual verdict.

| Field | Meaning when false | Recovery |
| --- | --- | --- |
| `storage` | Equipment storage could not be initialized. Individual checks are omitted. | Keep Pause and diagnose storage first. |
| `configuration` | No trustworthy assignment is available. The budget check is omitted. | Check and restore a reviewed equipment backup in Pause. |
| `manual_events` | Manual start deduplication is unavailable. | Keep Pause and preserve the manual journal for inspection. |
| `scheduled_runs` | Scheduled run history or a baseline write failed. | Keep Pause and inspect the schedule journal and assignment. |
| `pump_budget` | Daily reservations are unavailable. | Inspect the UTC date and follow the paused pump budget repair procedure. |

The first four checks contribute to `settings_checks.equipment`.
The pump budget gates pumps configured with a daily limit. Equipment
backups exclude both journals and the budget. A repair must never
assume that an uncertain run did not take place. The detailed group
is absent from MQTT and disappears from local status after recovery.

From .436 the manual event and scheduled run journals each have a
separate eight-byte presence record. The first reservation must pass
both journal and marker readback before a start. An intact older journal
acquires its marker at boot. A later boot with the marker and no journal
blocks release. An invalid marker also blocks release. Neither condition
is repaired by importing an assignment. If both records have disappeared
there is no durable evidence that this journal was previously in use.

From .488 a scheduled run must identify a switched port. A reservation,
skipped run or failed start cannot carry a start time or duration. A
started run requires a start time, and only completed or interrupted
commands can report elapsed time. Recovery after a power loss may find
either a reservation or a started command. Both become
`INTERRUPTED_UNKNOWN` with no measured duration. A contradiction blocks
release and leaves the original journal available for inspection.

On .437 a separate `budget-used` marker records use of the pump
budget. A marker with no remaining reservation data still requires
repair when daily limits are temporarily disabled. In Pause, a
successful `repair_pump_budget` can recover intact reservations or
reserve all three switched ports through the current UTC day. A
damaged or unreadable marker prevents this repair. Affected pumps
cannot be assigned a fresh allowance by disabling and re-enabling
their daily limit. The marker stays local to this controller.

Starting with .369, a fan policy save writes a version 2 record with an integrity
check. A valid version 1 record loads in place and upgrades on the next
successful save. Older firmware expects version 1. Before a downgrade, retain
the original settings and plan to restore them in Pause.

When the fan check fails, local status also lists `fan_policy_checks.FAN1` and
`FAN2`. An unreadable record, wrong length or unrecognized schema stays in
storage. A missing factory record must be saved successfully before release.
From Founder .417, a first negative key lookup is checked again before
initializing a fan policy or the Wi-Fi setup key. Conflicting results
leave the stored bytes untouched and the affected settings unavailable
for release. A clean restart can read the existing value.
To reset a failed channel to its defaults, send the local `repair_fan_policy`
command with numeric `fan` (1 or 2) and the current `boot_session_id` in
Pause, after stopping any output test. It saves Pause before repairing the
selected channel. From Founder .413, failure of either Pause write still
allows the other to revoke automatic release. The command reports the
failure and leaves the fan policy unchanged. Review the defaults after
successful repair before explicitly releasing operation. From .572, saving
Pause for this repair also invalidates older in-flight HTTP release
requests. They receive `CONTROL_CHANGED` and must be submitted anew.

The System view lists failed checks. The central settings warning names
the failed checks when available and opens the System diagnostics.
The diagnostics download includes only
the seven documented boolean fields inside `settings_checks`. The separate
`mqtt_settings_ok` boolean reflects `mqtt.settings_ok` when available.
From Founder .419 a conflicting broker or input key lookup makes that
check false. A conflicting input lookup also sets `mqtt.inputs_ok` to
false. A backup must check that flag before treating an empty binding
list as the saved configuration. No stored bindings are deleted.
MQTT settings can be unavailable while local control remains available.
When the application settings are readable, `optional_settings_checks`
reports `climate_inputs` and `targets` as booleans. Missing records use
defaults and pass. A present record that fails length, read or value
validation uses defaults and reports false. These checks are independent
of `settings_ok`. A successful save repairs the affected record and
clears its warning. System and the diagnostics export use only these two
fields from the optional group. From Founder .331, saving climate targets writes a
16-byte version-2 NVS record with a checksum over the version and both values.
Startup reads the existing 12-byte version-1 record without writing it. A failed
save retains the previous values. Older firmware uses its default targets when
it encounters a version-2 record; review both targets before releasing schedules
after a downgrade.
From Founder .332 a changed climate source selection writes an 88-byte version-2
record. Its checksum covers the version and both source IDs. Reading an existing
84-byte version-1 selection or confirming an unchanged pair leaves it intact.
A corrupt selection falls back to automatic pairing and reports `climate_inputs`
as false. Firmware through .331 also falls back to automatic pairing on a v2
record. Review the source pair after downgrading.
The Founder `set_mqtt_config` command validates the decoded host,
user and password as complete text. Their byte limits are 128, 64
and 128 respectively. Embedded zero bytes and ASCII control bytes
below 32 are rejected before saved settings or the active MQTT
connection can change.

From Founder .565, local status includes `rtc.boot_sample`. If the initial
RV-3032 read set the system clock, the object contains the UTC `epoch_s`,
monotonic `uptime_ms` immediately before setting it and the driver's
`backup_configured` flag at that point. This flag describes configuration
only. A battery switchover needs independent evidence. The sample is
`null` if startup did not use the RTC. The older `rtc.used_for_boot` flag
can also become true on a later probe or when enabling the RTC. Neither
recovery nor a subsequent time correction changes the initial sample.
Settings shows the original UTC time or indicates that the controller
did not use the RTC at startup. Older responses without the field omit
this row. MQTT telemetry omits `boot_sample`.

When the status clock snapshot has no valid epoch, `time_source` is
`none`. On Founder, `rtc.last_read_ok` reports whether the last
hardware-clock read returned a usable calendar value. The RTC's valid
read state can remain true if a system epoch exceeds its calendar range
and writeback is skipped.
The System view distinguishes this failure from configured but disconnected
MQTT and from MQTT with no broker configured.
When `schedule_resume_pending` is true, `schedule_resume_blocker`
can report the first unmet prerequisite as `OUTPUT_TEST`, `NO_AUTOMATION`,
`WAIT_TIME`, `STORAGE`, `OUTPUT_INIT`, `OTA` or `SETUP`.
System and the diagnostics download display this field only for a
pending automatic restart with a recognized blocker.
After the first MQTT connection attempt, status includes
`mqtt.last_connect_ms` and `mqtt.max_connect_ms`. They measure completed
calls to the MQTT library's connect method. From `.158` through
`.169` these fields cover TCP setup and the broker handshake.
In `.170` and later the connection method uses a prepared socket
and the fields cover the broker handshake. Builds before `.158`
also include synchronous hostname lookup.
Failed attempts count.
The maximum covers attempts since boot.
The System view displays both durations in milliseconds. Downloaded
diagnostics preserve the two numbers in `mqtt_connect` when available.
For a configured broker, `mqtt.broker_lookup_pending` indicates an active
IPv4 resolution and `mqtt.broker_lookup_failures` counts resolver queue
or lookup failures since boot. After a result is used by the loop,
`mqtt.last_broker_lookup_ms` and `mqtt.max_broker_lookup_ms` measure
the time from submitting the lookup to collecting the result, including
completed failures. The bench recorder tracks the lookup peak, the
number of samples reporting a pending lookup and the failure count delta.
When session establishment fails repeatedly, the controller waits 30, 60,
120, 240 and then 300 seconds between attempts. The cooldown starts when
the loop observes each failure. A successful subscription and availability
announcement reset it. Saving broker settings starts a fresh attempt.
While waiting after a failure, local status includes
`mqtt.retry_remaining_ms`. Zero means the timer has elapsed. A reconnect
also requires a usable Wi-Fi connection and an idle connection worker.
The System view rounds a positive wait up to seconds. Its diagnostics
export keeps the sampled milliseconds.
Since `.170`, `mqtt.tcp_connect_pending` indicates a TCP dial in
progress. `mqtt.tcp_connect_failures` counts worker launch and
connection failures since boot. `mqtt.last_tcp_connect_ms` and
`mqtt.max_tcp_connect_ms` record completed TCP dial durations.
Since `.171`, `mqtt.broker_handshake_pending` reports an MQTT
handshake in progress after TCP. `mqtt.minimum_free_mqtt_connect_stack`
reports the lowest free stack in bytes observed across completed
connection workers.
In `.172` and later, System shows these phases and metrics. The
diagnostics download includes the typed fields in `mqtt_transport`.
The offline report provides the TCP peak, failure count delta, pending
sample counts for both phases and the smallest observed worker stack.
After the first call to service a connected session, `mqtt.last_service_us`
and `mqtt.max_service_us` report elapsed microseconds inside the MQTT
library's loop, including synchronous command callbacks. The maximum covers
calls since boot. The soak recorder includes these two fields in each sample
and reports the largest observed maximum separately from the connection
peak and the overall MQTT loop-stage peak.
From `.159` through `.177`, `mqtt.receive_budget_disconnects` counts connections
that the transport closed at a receive poll at or beyond 1,000 ms
from the start of a connected service pass. The recorder reports
its observed increase. The library's remaining per-byte timeout and
synchronous processing still contribute to the measured service time.
Since `.178`, connected MQTT reads assemble at most one packet across
loop passes and read up to 512 bytes per pass. The receive budget starts
with the first byte and closes an incomplete frame after 1,000 ms.
`mqtt.receive_frame_disconnects` counts frames the connected receiver
rejects. The broker handshake still runs in the connection worker.
From `.179`, System displays this counter separately and the
diagnostics export includes it in `mqtt_transport`. The bench
recorder reports its increase independently of receive deadlines.
`mqtt.transport_write_failures` counts incomplete socket writes
since boot in `.160` and later. The transport retries temporary
socket backpressure within one 100 ms budget per write and closes
the connection if any bytes remain unsent. In .320, writes made during
the same connected MQTT service pass share that 100 ms budget. The recorder reports the
observed counter increase independently of telemetry publish failures.
Since `.161`, System displays an active broker lookup, the last and
maximum lookup durations, and the lookup, receive and write failure
counts when any are nonzero. The diagnostics download keeps the typed
subset of these fields in `mqtt_transport`. The broker address and
credentials are excluded.
`mqtt.session_setup_failures` counts failed writes of the command
subscription or retained online message after connecting. The controller
closes that connection without sending MQTT DISCONNECT and applies the
failure cooldown. Leaving usable Wi-Fi also closes the transport directly.
In both cases the broker can publish the retained offline Will.
From Founder `.237`, `mqtt.session_count` counts sessions since boot
that finished the command subscription and retained online write.
System and the diagnostics download expose the same count. An increase
between connected status samples indicates a new session.
`mqtt.command_ack_failures` counts acknowledgments that could not be
built or written. If the detailed command response is unavailable, an
acknowledgment can still carry the accepted or rejected result and its
command ID. A short transport write closes the session.
`mqtt.command_frame_drops` counts Founder command frames dropped
before payload validation when a PUBLISH is marked retained or its
header cannot be verified. Such frames generate no acknowledgment.
Founder .255 also counts and drops a PUBLISH sent to any topic other
than this controller's exact command topic.

#### External MQTT sensor inputs

Open **Sensors → Add sensor via MQTT** from Founder .576 or
**System → Erweitert → Externe MQTT-Messwerte** on earlier versions.
The paired HTTPS lab profile disables external inputs.
Choose a measurement and an input ID of 1–18 lowercase ASCII letters or
digits. From .577 a [gateway description](#discover-and-bind-an-external-sensor-node)
can fill both fields. Each Core accepts up to four distinct IDs. The source selector
in an automation rule shows each configured source as `mqtt/ID`.
The same source and measurement identify its series in live history.
The Core accepts readings only for exact locally configured input topics.

For example, add the input `room` for relative humidity and generate the
ACL for the test Core:

```sh
python tools/founder_mqtt_acl.py grova-core-001122334455 --input grova-core-001122334455 room
```

The publisher account `input-grova-core-001122334455-room` can write
to `grova/v1/cubes/grova-core-001122334455/input/room`. The Core account
can read that topic. Send a non-retained MQTT publication with a UTF-8
JSON body of at most 256 bytes. Set `epoch_s` to the actual measurement
time in whole UTC Unix seconds. Example shape:

```json
{"v":1,"epoch_s":1796731200,"unit":"%","value":47.5}
```

| Measurement | Unit | Inclusive input range |
| --- | --- | --- |
| `climate.temperature_c` | `C` | −80 to 150 |
| `climate.humidity_pct` | `%` | 0 to 100 |
| `climate.pressure_hpa` | `hPa` | 100 to 1300 |
| `climate.co2_ppm` | `ppm` | 0 to 1000000 |
| `light.lux` | `lx` | 0 to 200000 |
| `light.uv_index` | `index` | 0 to 100 |
| `distance.mm` | `mm` | 0 to 100000 |

Founder .577 accepts UV index and distance from external gateways. The
gateway distance limit allows for other ranging technologies. The local
VL53L0X driver still applies its own 30–2000 mm filter.

The receiver requires valid controller time, matching units, a finite
in-range number, and an advancing timestamp for that input. It adds
one second of uncertainty to the difference between the two whole-second
timestamps. A sample must be younger than ten seconds after this allowance.
New readings for the same input can therefore arrive at most once per UTC
second. Replayed retained messages, timestamps in the future and malformed
packets leave the previous measurement and its expiry unchanged. On broker
loss the input becomes unavailable and rules using it apply their configured
fallback. Reconnection requires a fresh publication. Local MQTT status
reports configured inputs, values, conservative ages and rejected packet count.

`GET /api/v1/signals` includes configured external sources in `mqtt_inputs`.
The exact-source query returns the original `sample_epoch_s` and
`age_upper_bound_ms` for a valid external reading. The exact millisecond
fields are null. The sensor descriptors endpoint lists each external
binding, unit, inclusive limits and timestamp resolution under
`mqtt_inputs`. Its physical serial inventory remains in `items`.

Founder .553 shows the users of an external input in the local MQTT
settings. Before restoring assignments, check the list of affected inputs.
Changing a quantity under the same ID removes the old binding. A direct
rule can use a fresh MQTT value. Climate calculations that combine samples
require precise timestamps, so a calculation using an MQTT v1 input remains
unavailable. Select local sensors for those calculations.

The local control command accepts the full replacement list:

```json
{"cmd":"set_mqtt_inputs","expected_inputs":[],"inputs":[{"id":"room","signal":"climate.humidity_pct"}]}
```

`expected_inputs` checks the prior bindings when supplied. Send an empty
`inputs` list to remove all bindings. A repeat of the active bindings
preserves the current session and its sample timestamps.

From .357 the local `restore_mqtt_inputs` command requires Pause, the current
`boot_session_id`, an `expected_inputs` list and a `backup` object with exactly
`format: "grova-mqtt-inputs"`, `version: 1`, the local `cube_id` and `inputs`.
The controller checks the current bindings before saving the replacement.
Founder .402 rejects a restore during automatic startup or a temporary
interlock with a pending release. Confirm Pause before restoring the bindings.
The scope carries only input IDs and signals.

#### Discover and bind an external sensor node

A sensor gateway with Python and `paho-mqtt==2.1.0` can publish readings
from a local sampler through the existing Founder input contract. Use a
stable, device-specific 12-digit uppercase hexadecimal hardware ID supplied
by the sampler. Each hardware ID and quantity has its own input ID. Run one
adapter process per quantity. The four-input limit includes node, shared
and manually configured inputs together.

```sh
python tools/founder_sensor_node.py describe grova-core-001122334455 001122AA55FF climate.humidity_pct > sensor.json
python tools/founder_mqtt_acl.py grova-core-001122334455 --node grova-core-001122334455 001122AA55FF climate.humidity_pct
```

Use the receiving Core's actual ID and the gateway's hardware ID.
`describe` runs offline with standard Python and needs no credentials.
In **Sensors → Add sensor via MQTT → Open sensor file**, select
`sensor.json`. The browser checks the version 1 description (UTF-8, up to
2 KiB), including the Core ID, derived input ID, topic, measurement,
unit, limits and timing. It fills the ID and measurement locally. Review
them and choose **Add input** to save. A file cannot provision broker
accounts, grant publish rights or add a driver to the Core.

Provision the generated account `node-grova-core-001122334455-n001122aa55ffh`
with a dedicated password. Set `GROVA_NODE_PASSWORD` for the adapter and
configure the Core input `n001122aa55ffh` for `climate.humidity_pct`.
The gateway requires MQTT 5, a synchronized UTC clock, the broker's
certificate name and its trusted CA certificate.

```sh
python tools/founder_sensor_node.py run grova-core-001122334455 001122AA55FF climate.humidity_pct --host broker.example.lan --ca private-ca.pem
```

By default the adapter expects the unit from the descriptor. For a
different sampler unit, add `--input-unit` to **run** and supply the
same unit in each JSON line. The adapter checks the converted range and
publishes in the Core's unit. The signal ID, timestamp, descriptor,
broker permissions and topic stay the same.

| Signal | Accepted alternative sampler unit | Published unit |
| --- | --- | --- |
| `climate.temperature_c` | `F` | `C` |
| `climate.pressure_hpa` | `Pa` or `kPa` | `hPa` |
| `distance.mm` | `cm` or `m` | `mm` |

For example, with `distance.mm --input-unit cm`, a sample with
`"unit":"cm","value":35` publishes 350 mm. The dashboard offers an
example conversion before you bind the input.

Pipe the sampler's UTF-8 JSON lines to this process. Each line includes
the sampler identity, signal, quality, unit, original measurement time and
value. For example (replace the timestamp with the measurement's UTC second):

```json
{"v":1,"node_id":"001122AA55FF","signal":"climate.humidity_pct","quality":"OK","epoch_s":1796731200,"unit":"%","value":47.5}
```

The adapter announces the capability on
`grova/v1/cubes/<cube>/nodes/<input_id>/descriptor` after each successful
connection. An operator or observer account can subscribe to
`grova/v1/cubes/<cube>/nodes/+/descriptor` to discover authorized nodes.
The retained descriptor lists protocol version, node, input, quantity,
unit, range, topic, minimum send interval and timeout. Its presence describes
a capability. Use the Core's input quality to determine availability.

Only matching, valid readings with advancing timestamps are sent, at most
once every two seconds per running adapter. A reading nine or more seconds
old is discarded. Samples are sent with QoS 0 and retain disabled. On loss
of fresh readings, the Core's ten-second expiry and local rule fallback
apply. A replacement hardware ID has a different topic and requires an
explicit binding. For decommissioning, stop the running adapter, run the
same command with `withdraw` in place of `run`, then remove the binding
and broker account. Withdrawal clears the retained descriptor.

#### Share a physical reading between two Cores

The optional Python relay forwards one physical signal from the source
Core's MQTT telemetry to a locally configured input on the target Core.
It runs on a LAN host with Python and `paho-mqtt==2.1.0`. Both Cores
and the relay need synchronized clocks and a connection to the same broker.
Use the actual Core IDs and the physical source string from the source
Core's `signals` array.

For example, configure the target input `room` as `climate.humidity_pct`
and include the route when generating the broker ACL:

```sh
python tools/founder_mqtt_acl.py grova-core-001122334455 grova-core-AABBCCDDEEFF --share grova-core-001122334455 grova-core-AABBCCDDEEFF room
```

The relay account in this example is `share-grova-core-AABBCCDDEEFF-room`.
Provision its own broker password and supply it to the process through
`GROVA_SHARE_PASSWORD`. Keep one relay process per shared input. Its
account may read the configured source's telemetry and write to the
selected target input. Start it with the broker's certificate name and CA:

```sh
python tools/founder_share_input.py grova-core-001122334455 grova-core-AABBCCDDEEFF room SHT4x@ch0/0x44 climate.humidity_pct --host broker.example.lan --ca private-ca.pem
```

The relay requires a valid reading with the selected physical source,
quantity and unit. It subtracts the sample age from the source clock,
rounds toward the older second and sends each advancing timestamp at
most once per process. The target also rejects duplicate timestamps.
Reconnect uses a clean session. Retained snapshots received when subscribing
are ignored. The target's ten-second expiry and local fallback still apply.
The source publishes telemetry every ten seconds, so even a healthy
connection can leave a freshness gap between updates. Use this route
for rules that tolerate the configured fallback between readings.

#### Use shared readings in local automation

Generate the ACL from the complete route list for one broker. For a
reading that feeds a rule, declare the route using `--automation-share`:

```sh
python tools/founder_mqtt_acl.py grova-core-001122334455 grova-core-AABBCCDDEEFF --automation-share grova-core-001122334455 grova-core-AABBCCDDEEFF room
```

This generates the existing restricted relay account. Start the relay as
described above. On the receiving Core, bind the rule to `mqtt/room` and
choose its demand policy, limits and missing-input fallback locally.
The relay can deliver a measurement to that input. The receiving Core
selects the output demand when multiple rules disagree.

With an automation route present, the generator checks **all** declared
Core-to-Core routes, including ordinary shares, and refuses a directed
cycle before printing the ACL. Include every route in one invocation so
indirect return paths across three or more Cores are visible. The check
covers the supplied plan; it does not inspect an independently edited
broker configuration or detect physical feedback through the installation.
Install a newly generated ACL only after checking the command succeeded.

In Founder .320, open **System → Erweitert → MQTT-Verbindung**. Enter
the broker's DNS name as it appears on its server certificate, choose
**TLS mit privater CA** and paste the public CA certificate in PEM format.
The switch changes the default port from 1883 to 8883. Enter a custom port
if needed. The broker administrator keeps the signing key offline and
installs the server certificate, its intermediates and its key at the broker.
The Founder uses the existing MQTT username and password inside TLS.

For the local `set_mqtt_config` command, add `"tls":true` and `tls_ca`
alongside the usual broker fields. One PEM CA certificate of at most
3072 bytes is accepted. Once configured, omit `tls_ca` to reuse it.
To replace the CA, supply a new certificate in the same settings write.
The controller persists the endpoint, credentials and CA in a single
settings record. Starting with .374, each save adds a versioned integrity
check over the complete record. A damaged record leaves MQTT disabled and
reports a failed MQTT settings check. Valid older plaintext and TLS records
remain readable and upgrade on the next successful save. Renewing the server certificate and key under the same
CA and DNS name requires no controller change. An empty host disables
MQTT and can retain the CA. Selecting plaintext explicitly saves
`"tls":false`. Existing plaintext configurations remain readable.

The controller waits for valid controller time. The connection worker
requires TLS 1.2 or later, a trusted chain with valid dates and a
matching DNS name before transmitting the MQTT CONNECT packet. TLS
failures close the socket and follow the reconnect cooldown. Local
status includes `mqtt.tls`, and for TLS settings also reports
`tls_clock_ready`, `tls_handshake_pending` and `tls_failures`. A failed
TLS attempt reports its category in `tls_last_error`. After a measured
attempt, `last_tls_handshake_ms` and `max_tls_handshake_ms` report the
most recent and longest TLS handshake durations in milliseconds. The
public CA and the MQTT password are omitted from status.

For a Mosquitto deployment, generate a candidate ACL with
`python tools/founder_mqtt_acl.py grova-core-001122334455`, substituting
the commissioned controller IDs. The command prints the ACL to stdout.
Use it with authenticated broker users, `allow_anonymous false`,
`password_file` and `acl_file`. Provision separate credentials for each
role and board. The controller's MQTT username is its exact `cube_id`.

| Authenticated user | Read | Write |
| --- | --- | --- |
| `<cube_id>` | command | availability, telemetry, virtual-signals, ack |
| `operator-<cube_id>` | availability, telemetry, virtual-signals, ack | command |
| `observer-<cube_id>` | availability, telemetry, virtual-signals, ack | — |

All grants are scoped to `grova/v1/cubes/<cube_id>/`. Publish commands with
RETAIN off. A broker can forward a retained publication to an existing
subscription as a live message, then mark it retained on a later subscription.
The controller checks boot binding, deadlines and duplicate IDs for live
output requests and drops retained deliveries before dispatch. The ACL
governs topic access. Transport privacy requires a separately qualified
network boundary. [Mosquitto configuration reference](https://mosquitto.org/man/mosquitto-conf-5.html)

From Founder `.202`, `telemetry` preserves operational status, including
controller and boot identity, health, measurements and equipment revision.
The board IP and the broker's host, port and username appear only in local
status. The broker password is never included in status.

`mqtt.telemetry_build_failures`, `mqtt.telemetry_oversize_skips` and
`mqtt.telemetry_publish_failures` count skipped or unsuccessful publishes
to the Founder `telemetry` topic since boot. From `.210`, if the full
status cannot fit, the controller can send the operational summary with
`mqtt_status_compact:true`. It retains controller and boot identity,
equipment revision, health, Pause and selected signal values. Retrieve
detailed equipment, physical sensors and events from the local API. The
`mqtt.telemetry_compact_published_count` counter counts successful sends
of those summaries and is included in `mqtt.telemetry_published_count`. From `.212`, System
shows compact sends when the count is positive. The diagnostics download
retains the count when it is an unsigned integer at most equal to total
status sends.
The packet limit includes
the MQTT header and topic overhead inside the 32 KiB buffer. A failed
build or oversized snapshot still allows the separate virtual-signals
publish. A failed in-budget publish closes the MQTT transport and retries
at the next eligible connection attempt.

`mqtt.telemetry_timing` appears after the first status publish cycle.
Its `last_build_us` and `max_build_us` cover snapshot and topic construction.
`last_bytes` and `max_bytes` count the status body, including a body that
exceeds the MQTT packet limit. `last_send_us` covers the synchronous
publish call and is omitted on cycles without a publish call.
`max_send_us` is available after the first call. Send times include
transport failures and the maxima cover the current boot.
The bench recorder preserves these timings and the three failure
counters. The offline report summarizes their observed peaks and deltas.
System diagnostics show the latest and peak build and send times in
milliseconds and the three failure counts when failures occur. The
bounded download includes available unsigned timings, payload sizes and
failure counters under `mqtt_telemetry`.
From `.206`, System also shows virtual-signal build and send timings and
the separate successful-send counts. The diagnostics download keeps the
virtual metrics and its counter under `mqtt_virtual_telemetry` and the
status send count under `mqtt_telemetry`.

From `.201`, `mqtt.telemetry_published_count` and
`mqtt.virtual_telemetry_published_count` count successful client sends
since boot and start at zero. They exclude build failures, oversize skips
and socket write failures. These QoS 0 counters measure the controller's
send result. Delivery to subscribers requires separate broker evidence.

From `.198`, `mqtt.virtual_telemetry_timing` reports the same timing
and size fields for the separate `virtual-signals` snapshot, plus
`build_failures`, `oversize_skips` and `publish_failures`.
The report appears after the first virtual publish cycle. The offline
bench report preserves its peaks and observed counter changes apart
from the `telemetry` topic.

`i2c_root_scan` reports completed scans, failures acquiring an isolated
root scope and transport failures during a probe. All three counters
cover the current boot. `inventory_age_ms` measures elapsed time since
the last complete scan and is null before that scan. An aborted scan
leaves both the inventory and its timestamp intact.
Its `mux_state` is `unknown` before topology detection, `absent` for a
direct bus, `isolation_required` after a known mux loses isolation or
`available` after a successful mux operation. `mux_present` remains the
availability boolean. System diagnostics show the topology, last complete
scan age and fault counts. The bounded download includes these fields
when their values match the expected types.

The `virtual_sensor_settings_ok` boolean reflects `virtual_sensors.settings_ok`
when available. When `virtual_sensors.settings_ok` is explicitly false, a
central warning links to the System diagnostics. The operation banner
continues to display `rest_mode.enabled`. The export includes aggregate
counts under `sensors`, with `virtual_configured` set to null when
configuration is unavailable. Sensor
identifiers, definitions and readings are excluded. The `rule_inputs` object
counts valid, unusable and unchecked inputs of enabled automatic rules. It
contains only counts.

The status field `missing_virtual_rule_references` counts bindings from enabled
automatic devices and fan ports to named virtual signals that are absent from
the loaded configuration. This check is independent of measurement freshness
and the first rule evaluation. The browser diagnostics download includes this
count when the controller reports it. Virtual-sensor backup restore also validates
physical input references against this catalog before pause or storage writes.
Supported inputs can be restored while the corresponding sensor is disconnected.

The status field `unsupported_physical_rule_references` counts enabled
automatic bindings whose model, connector, address or quantity is unsupported.
This is independent of discovery and also appears in the browser diagnostics
download. A supported sensor that is disconnected is represented by its
runtime input quality. Device backup restore rejects unsupported physical
rule references before pausing or writing the configuration.

### Schedule recovery after a storage fault

From .438 a normal boot checks all six mandatory storage groups before
automatic release. A clock awaiting synchronization or a station awaiting
connection is distinct from a failed clock or network settings store.
If a pending release encounters a storage fault, the controller attempts
to persist Pause. An unreadable operation record leaves the separate Rest
byte available to close. An unreadable Rest byte leaves a readable Run
record available to revoke.

When both records are unreadable, `founder-app/resume-block` can retain
the lock across a later boot without overwriting either unreadable record.
From .572 the controller also tries this block when neither Pause write
can be confirmed during a stop or fan repair, or when a rejected release
could still leave both stored records authorizing Run. A failed
`stop_all` retries Pause once, including an unconfirmed block write, and
returns the original failure. A short, unreadable or inconsistent block
also prevents release.
`pause_save_failed` and `settings_checks.application` indicate that
verified Pause is required. Save Pause or use Stop, check the settings
and release separately. Firmware through .437 cannot enforce this block.
Confirm that both Pause records were saved before a downgrade.

If all relevant storage writes fail, only the current boot is guaranteed
to stay paused. Keep loads isolated through storage diagnosis and recovery.

### Schedule recovery after a fault reset

A brownout, panic or watchdog reset starts the Founder controller paused and
revokes any earlier automatic release. The firmware saves Pause using its
existing configuration. If that write fails, it reports `schedule_resume_error`
and tries to revoke the separate operation record. From Founder .408, a
mandatory Pause also revokes a readable Run record if the Rest byte or
its namespace could not be read. The damaged or unreadable setting remains
available for diagnosis. If neither write succeeds,
Pause is enforced for the current boot. A successful explicit release is
required to restore an automatically resumable schedule after a persisted
fault pause.

From Founder .254, `rapid_restart_pause` reports whether a sequence of
short boots selected this same Pause policy at startup. A cold start counts
as one. Each following software reset increments the count up to three.
Two completed application control passes at least 60 seconds apart clear
the retained count. A software boot reaching three revokes the saved
release before schedule recovery. The flag records the boot decision and
remains visible after an operator explicitly releases Pause.

`loop_timing.last_us` reports the most recently completed main-loop body in
microseconds. `loop_timing.max_us` reports its maximum since boot. Both exclude
the intentional end-of-loop delay and include wall time spent in synchronous
I/O or task preemption. They measure completed main loops, not independent
hardware cutoff latency. The System view displays both values in milliseconds.
The diagnostic download preserves the API values in microseconds.
The status also reports `max_loop_stage` and `max_loop_stage_us`. These identify
the longest section within the loop that set the overall maximum. Sections are
`wifi_ota`, `sensors`, `clock`, `display_input`, `web`, `serial`, `mqtt`, and `control`.
Older firmware reports the combined stage as `web_serial`.
Earlier builds reported the combined stage as `sensors_clock`.
The measurement includes waiting and preemption during each section.

`loop_timing.max_stage_us` reports each individual section peak since boot,
including peaks outside the overall longest loop.
The System view shows the section with the highest recorded peak. The
diagnostic download preserves all recognized section peaks in microseconds.

When the controller attempts an OLED frame flush, `loop_timing.oled_frame`
reports `last_render_us`, `last_flush_us`, `last_flush_ok`, `max_render_us`
and `max_flush_us`. Rendering covers clearing and drawing the canvas. The
flush includes display page conversion, change detection and any I²C frame
writes. The timings exclude separate bus acquisition, presence probes,
initialization and power or contrast commands. Both peaks are independent
since-boot maxima and include failed flush attempts. A skipped frame leaves
the last values and peaks as they were. The object is omitted before the
first attempt.

A regular OLED flush sends at most two changed display pages per loop.
A later loop can continue the same canvas. Such a continuation reports
`last_render_us: 0`. `last_flush_ok` indicates whether the latest pass
encountered a write error. It can be true while pages remain to be sent.

From Founder `.247`, `timed_digital_cutoff` is present before the first
independent timer expiry, with all three fields set to zero. Older versions
include it after the first timed digital output expires. `deadline_count`
counts expired channels since boot. `last_lag_us` is the greatest delay between an armed deadline and its
observation by the interrupt handler in the latest expiry tick.
`max_lag_us` is the peak since boot. Manual stops do not count. The lag
describes firmware timing. Electrical cutoff latency requires an external
measurement. From .352 local status also includes `outputs` keyed by physical port
after a timer expiry. Each entry gives the count, latest lag and maximum for
that port. Ports with zero expirations are omitted. The snapshot uses one
timer lock for all counters. Since `.163`, System and the diagnostics download show
the expiration count and firmware timer lag when available.
From .508 the System panel shows the timer and any known restart
blocker in the selected boot language. These rows disappear when
the connection is lost or a newly visible page awaits fresh status.
The JSON download keeps the original codes and integer microseconds.
The soak recorder retains these fields and reports the observed peak and
count delta. An offline `--report` with `--max-cutoff-lag-us` requires
an available, unsaturated peak at or below the requested limit.

From .492 the local system view distinguishes zero expirations from
unverifiable timing. If a port breakdown is present, all entries must
be valid, the counts must sum to the total, and the reported latest and
peak lag must be accounted for. The support download omits inconsistent
or count-saturated timing instead of exporting a partial breakdown.
Older aggregate-only snapshots can still supply the total.

`--require-no-timed-cutoffs` requires valid counter values in every sample
and zero new expirations over the recording.

For OTA evidence, `check_ota.py --require-idle-counters` compares two
paused status reads, enclosing the requested exports if any. It records
the seven commanded-usage pairs and the verified global and per-port
timer totals in `idle_counters`. Missing, inconsistent, saturated or
changing counters prevent a receipt. Use a build with local port
breakdowns if any digital deadlines have elapsed. These snapshots
describe software activity only.

`history_capture_timing` appears after the first history capture.
It reports `capture_count`, `last_capture_us` and
`max_capture_us` since boot. The measurement covers live ring pruning,
source collection and the available aggregate tiers. The counter
saturates at the unsigned 32-bit maximum.

`history_http_timing` reports the most recent response and independent
peaks since boot for each requested history route. Its keys are `live`,
`daily`, `weekly`, `monthly`, `summary`, `sensor_series` and `system`. A route is omitted until it
has responded. Each row provides `last_status`, `last_bytes`,
`last_build_us`, `last_send_us`, `max_bytes`, `max_build_us` and
`max_send_us`. `response_count` counts finished send attempts and
`unavailable_count` counts those with HTTP 503. They accumulate since boot
and saturate at the unsigned 32-bit maximum.

Build time covers validation and JSON generation after extraction of request
parameters. From .571 history send time includes formatting the header,
writing to the socket, time between loop passes and the HTTPS close alert
when applicable. The row updates on completion, failure or timeout. Body
bytes describe the intended JSON. Request parsing and later network
delivery are outside these counters.

`preview_http_timing` uses the same fields for `automation_saved`
(automation GET), `automation_draft` (automation POST), `profile_bindings`,
`profile_import`, `climate_score`, `restore`, `sensor_redundancy`, `history_recipe`
and `pid`. Each row first appears after a request reaches its
preview builder. Setup-network, media-type, body-size, body-framing and
slot-syntax rejections occur before measurement. A declared body above
12 KiB for automation draft or profile bindings, or above 14 KiB for
profile import, returns HTTP 413 before the application copies it from
the HTTP server. The reported status and bytes include
builder errors and the complete HTTP 503 fallback body.

`snapshot_http_timing` uses the same fields for `events`, `signals`,
`equipment_configuration`, `virtual_sensor_configuration`, `dashboard_layout`,
`memory_blocks` and `sensor_descriptors`. The
setup-network rejection for the virtual-sensor download occurs before
measurement. HTTP 503 replies count the complete fallback body.
The soak recorder retains these per-route measurements and reports
peaks and observed response and unavailable count deltas.
Repeated `--snapshot-route` options exercise those downloads in a bench
workload. Snapshot and history probes share one additional GET per
sample interval. The recording retains status, size and errors without
storing the downloaded documents.
Bench reports also include client-observed status and per-route read
peaks in milliseconds. These include network wait and body reads and
are separate from the controller's response timings.

`status_http_timing` uses the same fields for the shared
`GET /api/v1/status` and `GET /api/status` handler. Each reply includes
the previous HTTP status send attempt and peaks through that attempt.
The first reply after boot omits the object. Serial and MQTT status
generation can read these counters without updating them.
From Founder `.243`, local status includes `ota_hostname` while
`ota_ready` is true. The field contains the configured mDNS label
without the `.local` suffix. System shows the full hostname.
From Founder .404, confirm Pause before changing the OTA hostname.
A temporary pause with automatic resume pending cannot authorize a change.

From .350 local status also carries `ota_hostname_prefix`. In Pause, the local
command `{"cmd":"set_ota_hostname","prefix":"nursery"}` saves a prefix for the
next boot. Use up to 24 lowercase ASCII letters, digits or internal hyphens.
An empty string restores the default. The full label includes the MAC suffix.
From .358 the stored prefix carries a version and checksum. A valid legacy
prefix remains readable. An explicit save upgrades it. A failed read or
checksum selects the MAC-derived default for this boot and reports
`ota_hostname_settings_ok: false` in local status. System allows repair in
Pause. Firmware .350–.357 uses its default hostname on seeing the new record.
From .432 a save requires a write acknowledgement and exact readback.
If the result is uncertain, the current advertised hostname stays active,
`ota_hostname_settings_ok` becomes false and the reported saved prefix
is empty. This does not confirm a reset to the default. Review the draft
and save explicitly in Pause. On reboot a valid stored record determines
the active label even if the previous acknowledgement was lost.

From .545 the dashboard also discards a status request already in flight
when the reply to a command is lost. The System panel hides the active
hostname and disables saving until a new status succeeds. Reconnection
does not replay the command. Check the saved prefix separately.

For a post-boot receipt from .358 or later, add `--expect-ota-hostname LABEL`
to the usual `check_ota.py` command. The check requires a healthy prefix
record and agreement between the expected label, the active label in local
status and the saved prefix with the board's MAC suffix. A prefix queued for
the next boot cannot pass under the old active label. LAN name resolution is
a separate physical network check.

To check OS name resolution as part of this receipt, use the
station's literal IPv4 origin with both `--expect-ota-hostname LABEL`
and `--verify-local-name`. The label excludes the `.local` suffix.
The checker asks the computer's resolver for the IPv4 addresses
of `LABEL.local.` before the first read and after the last. Each
answer set must contain exactly the supplied address. All HTTP
requests use that address. Each status must also confirm the
station IP, connected state and absence of direct mode. A failed
check leaves any previous backup in place. A successful receipt
adds `ota_hostname_ipv4_verified: true`.

Resolver caches can hide competing responders. This check covers
the IPv4 results visible to that computer. Verify discovery on
the LAN separately. If answers disagree, check the OLED address
and board ID, resolve the naming conflict, then repeat the check.

From `.215`, the HTTP status headers and body share one 250 ms socket
write budget. An incomplete write closes the connection. Clients can
retry the read after a connection or body error. `last_send_us` measures
elapsed time through the synchronous send. `last_status` and
`last_bytes` describe the intended reply. `status_http_send_failures` counts
incomplete status writes separately from the HTTP 503 count. From .280,
`last_status_write_failure` retains the last incomplete status write in this
boot, including after a later successful reply. Its `reason` is `deadline`,
`socket_error`, `zero_write` or `no_socket`. Its `requested_bytes` and
`accepted_bytes` describe the individual header or body write at the local
socket. Founder .287 also reports the write phase (`header` or `body`). The System view displays the reason and byte counts and includes them in its local download. The bench recorder separately measures bytes received by the client.
From `.229`, history and snapshot groups also report
`send_failure_count` per observed route. Snapshots retain a 250 ms
header-and-body send budget. From .571 history GETs yield when the
socket is blocked. The sender stops after 250 ms without a successful
write or after 1000 ms in total, whichever comes first. Both deadlines
are checked on the next sender pass. This allows a large history to
span multiple TCP windows. The HTTP status and bytes in timing rows
still describe the intended response.
From `.230`, saved automation and read-only POST previews use a 250 ms
send budget and report the same per-route failure counter.
An offline report can qualify preview send failures and controller response
peaks from the status samples while a separate client exercises the route.
[Report options](../tests/README.md#hardware-free-checks)
From `.217`, System shows the since-boot count and includes the same
unsigned counter in the bounded diagnostics download.
From `.233`, System and the diagnostics download also include the totals
for incomplete history, preview and snapshot sends. The download stores
these three optional totals under `http_route_send_failures`. Each
available group sums its known routes with valid counters.

The status builder can reserve its output buffer using the previous
response size, rounded up to a KiB and capped at 32 KiB. The cap
applies to the reservation. The response can grow beyond that size as
needed, and if the reservation fails the buffer grows as it is written.

If the status object or any appended section cannot be written completely,
both status aliases return HTTP 503 with
`{"error":"STATUS_MEMORY"}`. The serial `status` command prints the same JSON
error. MQTT skips the failed status snapshot and can still publish the
separate virtual-signals snapshot.
The HTTP timing counters include the status and body size of the error.

## Legacy V1 API reference

The legacy `GET /api/status` and `GET /api/v1/config` routes return HTTP 503
with `{"error":"STATUS_MEMORY"}` if the shared fan policy section cannot be
written completely.

The cube is designed to work locally first. HTTP APIs are available on the ESP web server when Wi-Fi is connected. MQTT is optional and can be used by a local server, app, automation layer, or future cloud bridge.

## HTTP Endpoints

```text
GET  /api/v1/status
POST /api/v1/control
GET  /api/v1/config
POST /api/v1/config
```

Legacy aliases without `/v1` may exist on the prototype firmware, but new integrations should use `/api/v1/...`.

## Status

```text
GET /api/v1/status
```

Returns the current cube state as JSON, including:

- firmware version and build metadata
- temperature and humidity
- active climate targets
- warning and health state
- Wi-Fi/time status
- optional RTC status when present
- grow mode
- fan state, winning demand producer/rule, interval demand, and schedule demand
- light state
- pump state and event-lock safety status
- sensor state

## Control

```text
POST /api/v1/control
```

Send a JSON command body.

### Grow Mode

```json
{"cmd":"set_grow_mode","mode":"GROWTH"}
```

Supported modes:

```text
GERM
GERMINATION
GROWTH
GROW
HARVEST
```

### Light Mode

```json
{"cmd":"set_light_mode","mode":"AUTO"}
```

Supported modes:

```text
AUTO
ON
OFF
MAN_ON
MAN_OFF
```

### Fan

```json
{"cmd":"set_fan_auto","fan":1}
```

```json
{"cmd":"set_fan_manual","fan":2,"percent":50}
```

If `fan` is omitted, Fan 1 is used for backward compatibility. Both fan modes
and manual values are persisted in the fan policy.

### Fan Policy

Both fans expose the same policy sections. Updates can be sent as a control
command over HTTP/MQTT, or without `cmd` to `POST /api/v1/config`.

```json
{"cmd":"set_fan_policy","fan":1,"section":"automation","base_percent":0,"minimum_run_ms":60000}
```

```json
{"cmd":"set_fan_policy","fan":1,"section":"rule","rule_index":0,"enabled":true,"signal":"climate.temperature_c","direction":"above","target_source":"climate_temperature","lead_before_target":1.5,"full_load_beyond_target":7.0,"hysteresis":0.5,"max_signal_age_ms":10000,"missing_signal":"safe_output","curve":"normal"}
```

```json
{"cmd":"set_fan_policy","fan":2,"section":"interval","enabled":true,"period_ms":600000,"run_ms":120000,"start_delay_ms":600000,"percent":30}
```

```json
{"cmd":"set_fan_policy","fan":2,"section":"schedule","schedule_index":0,"enabled":true,"start_minute":480,"end_minute":1200,"percent":30}
```

Schedules use local minutes after midnight (`0..1439`), require valid system
time, and may cross midnight. Each fan has three schedule slots and six curve
rule slots. Base, curve, interval, and schedule requests are combined by taking
the highest requested percentage.

Device behavior can also be configured per fan:

```json
{"cmd":"set_fan_policy","fan":1,"section":"device","minimum_percent":25,"maximum_percent":100,"startup_boost_percent":60,"startup_boost_ms":1500,"ramp_up_pwm_step":4,"ramp_down_pwm_step":2,"ramp_interval_ms":100,"stall_minimum_check_percent":30,"stall_minimum_rpm":100,"stall_fault_delay_ms":8000}
```

Reset one fan to the compiled safe defaults:

```json
{"cmd":"set_fan_policy","fan":2,"section":"reset"}
```

`GET /api/v1/config` returns the complete effective policy, policy schema,
storage readiness, device settings, rules, interval, and schedules. Updates
are normalized to safe limits, stored as one versioned NVS policy per fan, and
applied after safely stopping that channel.

### Light Schedule

```json
{"cmd":"set_light_schedule","on_hour":8,"off_hour":20}
```

Hours are whole-hour values from `0` to `23`.

### Pump Schedule

```json
{"cmd":"set_pump_schedule","hour":8,"minute":45}
```

Minutes should use 5-minute steps.

### Pump Duration

```json
{"cmd":"set_pump_duration","duration_s":10}
```

Automatic pump duration is limited to `1..10` seconds.

### Pump Test

```json
{"cmd":"pump_test","action":"start"}
```

```json
{"cmd":"pump_test","action":"stop"}
```

Pump tests do not count as scheduled pump events. They are blocked by Rest Mode and still obey the hard runtime limit.

### Climate Targets

```json
{
  "cmd": "set_climate_targets",
  "day_temp_c": 23.0,
  "night_temp_c": 20.0,
  "day_hum_pct": 60,
  "night_hum_pct": 55
}
```

Climate targets are the fan automation setpoints.

### Warning Limits And Deprecated Legacy Fan Curve

```json
{
  "cmd": "set_config",
  "temp_min_c": 18.0,
  "temp_max_c": 28.0,
  "hum_min_pct": 45,
  "hum_max_pct": 85,
  "temp_over_c_0": 0.0,
  "hum_over_pct_0": 0,
  "fan_pct_0": 25
}
```

The warning-limit fields remain supported. The five legacy `fan_pct_*` curve
fields are retained for compatibility but are not consumed by the layered fan
controller. New integrations must use the fan-policy rule API above.

### RTC Config

```json
{"cmd":"set_rtc_config","enabled":true}
```

```json
{"cmd":"set_rtc_config","enabled":false}
```

RTC support is optional and disabled by default. It is intended for DS3231/DS1307-compatible modules at I2C address `0x68`. When enabled and valid, the RTC can seed ESP system time at boot while NTP remains the primary online time source. Status and MQTT telemetry include `time_source` and an `rtc` object with `enabled`, `present`, `valid`, `used_for_boot`, `last_read_ok`, and `last_write_ok`.

## MQTT

Topic structure:

```text
grova/v1/cubes/{cube_id}/telemetry
grova/v1/cubes/{cube_id}/command
grova/v1/cubes/{cube_id}/ack
```

MQTT command payloads use the same command shape as the HTTP control API. Include a `cmd_id` if the caller wants to match an ACK:

```json
{"cmd_id":"example-1","cmd":"set_fan_manual","percent":50}
```

ACK topic:

```text
grova/v1/cubes/{cube_id}/ack
```

Example ACK:

```json
{
  "cube_id": "grova-cube-001",
  "cmd_id": "example-1",
  "ok": true,
  "response": {
    "ok": true,
    "message": "fan manual updated"
  }
}
```

### Fixed-rate usage meters

Founder .464 adds `usage_meters` to local status. A verified record
reports `settings_ok`, `revision` and up to three `items`. Each entry
pins a primary digital load to its equipment revision and configuration
fingerprint. An auxiliary supply for a variable load is ineligible.

Each window begins with the output off. From .507 a stored positive
duration without a start invalidates the meter table even if its checksum
matches. The controller reports the table as unavailable and leaves the
record untouched. The browser withholds estimates and save or resume
actions when reported totals contradict a saved baseline. An additional
start can contribute less than a millisecond.

The local `usage_meter` command requires `action`, `output`, the current
`boot_session_id`, `expected_revision` for the meter table,
`expected_equipment_revision` and `confirm: true`. Save Pause and stop
any output test before making a change.

| Action | Effect |
| --- | --- |
| `start` | Create an empty meter and start counting future commands. Require `unit`, `rate_milli` and `threshold_milli`. |
| `save` | Add the current unsaved delta once and advance the baseline. |
| `resume` | Start a fresh window after boot without importing earlier commands. |
| `clear` | Remove only the specified meter, including a stale association. |

Rates and thresholds are positive unsigned 32-bit integers. With `Wh`,
enter mW and mWh. With `mL` for a pump, enter µL/s and µL. Status exposes
`saved_on_ms` and `saved_starts`. For `counting` and `saved`, the totals
`on_ms` and `starts` drive the estimate in the selected unit. The
`threshold_reached` warning compares unrounded duration with the first
millisecond that reaches the configured amount. `assignment_changed`
or `counter_invalid` suppresses both fields. The threshold has no
actuation or pump protection authority.

The version 1 `founder-app/usage-meters` record occupies 112 bytes.
Status polling performs no saves. Counters reject regression, saturated
starts and durations beyond the exact JSON integer range. After a lost
reply check the saved totals and table revision before proceeding.
The version 1–9 configuration archives omit these counters and the
separate phase cursor.

### Fan diagnostics during Pause

From Founder .565, the fan under test reports `mode: REST` and
`reason: OUTPUT TEST`. A healthy idle fan reports `REST OFF` as its
reason. A latched tachometer fault takes precedence over Pause and
reports `tacho_fault: true`, `mode: FAULT` and `reason: STALL OFF` on
the affected channel. Ending the test leaves a latched fault visible.

### Commanded fan usage

From .284, `fan1` and `fan2` in Founder status each expose
`commanded_usage_since_boot` with `on_ms` and `starts`. The driver
counts a transition from zero to positive PWM once, including a paused
port test or startup boost. Positive duty changes belong to the same
interval. The monotonic boot clock includes an ongoing interval in reads.
The driver accumulates microseconds before reporting whole milliseconds.
Starts saturate at 4,294,967,295. A reboot clears both values.
RPM is the independent tachometer measurement. Airflow and power estimates
require their own calibration.

### Commanded auxiliary output usage

From .285, each of the five `outputs` rows reports
`commanded_usage_since_boot` with the same `on_ms` and `starts` units as
the fans. Switches count from GPIO drive until the off command, including
timer-interrupt cutoff. A switch row snapshots its duty and counters under
one lock. The two 0–10 V ports count time commanded above zero after
quantization to the 12-bit PWM output. Changing a positive level does
not begin a new interval. Assignment changes preserve physical port totals
for this boot. None of these counters measures load current or water flow.

### Founder Home Assistant discovery

The default configuration includes five environmental measurements.
For named virtual signals, see [VPD](#named-vpd-in-home-assistant) and
[other climate quantities](#named-climate-signals-in-home-assistant).

Generate the optional Mosquitto ACL with `python tools/founder_mqtt_acl.py --home-assistant grova-core-001122334455`, listing all commissioned cube IDs. Provision the generated users. Configure the Home Assistant MQTT integration with `founder-homeassistant`, the default discovery prefix and birth/last-will messages disabled for this read-only account. Use `founder-discovery` for provisioning. The controller continues to publish its existing telemetry and availability.

Generate the document and publish to the exact topic printed by the tool. The example assumes broker address, authentication and TLS are configured in the publisher's Mosquitto client settings.

```sh
python tools/founder_ha_discovery.py grova-core-001122334455 discovery.json
mosquitto_pub -q 1 -r -t homeassistant/device/grova-core-001122334455/config -f discovery.json
```

Re-publish on the same topic to update the same entities. Temperature, humidity, pressure, CO2 and illuminance use the selected environmental readings in full and compact Founder telemetry. A missing reading maps to unknown. Availability follows the board's retained online/offline state and readings expire after 60 seconds without telemetry. To remove this device's discovery entry, publish an empty retained payload with `mosquitto_pub -q 1 -r -t homeassistant/device/grova-core-001122334455/config -n`. [Home Assistant device discovery](https://www.home-assistant.io/integrations/mqtt/#device-discovery-payload) and [numeric MQTT sensor states](https://www.home-assistant.io/integrations/sensor.mqtt/)

#### Named VPD in Home Assistant

Use the exact `source` and signal `id` from a healthy
[virtual snapshot](#founder-mqtt-virtual-climate-signals). The source
token stays stable across renames. Choose `climate.air_vpd_kpa` for air
VPD, `climate.leaf_vpd_kpa` for measured leaf temperature or
`climate.leaf_vpd_estimated_kpa` for estimated leaf temperature. Repeat
`--vpd SOURCE QUANTITY` for each desired entity in the same document.

```sh
python tools/founder_ha_discovery.py grova-core-001122334455 discovery.json --vpd virtual/12AB34CD56EF7890/1 climate.air_vpd_kpa
python tools/founder_mqtt_acl.py --home-assistant --ha-virtual-signals grova-core-001122334455 grova-core-001122334455
```

#### Named climate signals in Home Assistant

Use `--virtual-signal SOURCE QUANTITY` for any of the three VPD IDs
above or the following signals. Copy each pair from the same snapshot
item. Repeat the option for additional entities. Both options share a
limit of eight distinct sources and reject duplicate pairs.

| Quantity | Snapshot unit | Display unit |
| --- | --- | --- |
| `climate.dew_point_c`, `climate.wet_bulb_estimated_c` | C | °C |
| `climate.absolute_humidity_g_m3` | g/m³ | g/m³ |
| `climate.temperature_difference_k`, `climate.dew_point_margin_k` | K | K |
| `climate.humidity_difference_pp` | pp | pp |
| `climate.co2_difference_ppm` | ppm | ppm |
| `climate.drying_potential_g_kg`, `climate.drying_potential_estimated_g_kg` | g/kg | g/kg |
| `climate.saturation_vapor_pressure_kpa`, `climate.vapor_pressure_kpa` | kPa | kPa |

```sh
python tools/founder_ha_discovery.py grova-core-001122334455 discovery.json --vpd virtual/12AB34CD56EF7890/1 climate.air_vpd_kpa --virtual-signal virtual/12AB34CD56EF7890/1 climate.dew_point_c
```

The `--ha-virtual-signals` ACL example above authorizes the Home Assistant reader for this Core's
**entire** `virtual-signals` snapshot, including other named signals.
Selection affects which entities appear. Keep the existing full list
of controllers and other options when generating the broker ACL.
Grant this extra subscription only on selected Cores. The tools generate
local output. Provision the topics through the existing workflow above.

Each entity uses the Core, stable source and quantity for its unique ID.
The template passes through the controller's numeric value. Unit mismatches, ambiguous rows,
missing sources, unavailable settings and non-OK or expired samples
produce `None`, which [Home Assistant maps to unknown](https://www.home-assistant.io/integrations/sensor.mqtt/#state_topic).
The sensor expires after 30 seconds without a snapshot. An omitted
source clears its value. Removing the discovery entity itself requires
a separate [discovery update](https://www.home-assistant.io/integrations/mqtt/#device-discovery-payload).
