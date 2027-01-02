# Founder access and permissions

SEC-001 · 28 December 2026 · Founder .579

The [local access decision](architecture.md#founder-local-access-decision)
keeps LAN access open on regular `founder-dev.20261231.593` devices.
These devices have no individual HTTP accounts or role checks. A matching
request header identifies a local request or its intended controller. It
cannot establish the person's identity.

The opt-in [paired lab profile](#paired-lab-profile) adds HTTP and MQTT
role checks. Use it only on an isolated bench. The S3 serves every web
route over [HTTPS with a per-Core certificate](founder-https.md). This
lab image contains the server private key. Keep it on the trusted build
host and the designated Core.

## Current HTTP access

The columns describe the interface checks shared by both profiles. Lab
requests also need the permissions below. An allowed request can still
fail validation or an output interlock. Setup means
the provisioning AP before direct commissioning. Direct means its
explicitly commissioned mode, accessed through the AP IP address.
Station means the connected home network.

| Requests | Setup | Direct | Station |
| --- | --- | --- | --- |
| `GET /` | Setup page | Dashboard | Dashboard |
| `GET /wifi`, `GET /api/v1/wifi` | Read | Read | Read |
| `POST /api/v1/wifi`, `POST /api/v1/wifi/scan`, `GET /api/v1/wifi/scan` | AP request | AP request | Setup key |
| `POST /api/v1/wifi/direct` | AP request | Already commissioned | Denied |
| `POST /api/v1/wifi/address` | Denied | Denied | Station IP and setup key |
| `GET /api/status`, `GET /api/v1/status`, `GET /api/v1/signals`, `GET /api/v1/events`, `GET /api/v1/diagnostics/memory` | Denied | Read | Read |
| `GET /api/v1/history`, `GET /api/v1/history/daily`, `GET /api/v1/history/weekly`, `GET /api/v1/history/monthly`, `GET /api/v1/history/summary` | Denied | Read | Read |
| `GET /api/v1/history/system` | Denied | Read | Read |
| `GET /api/v1/configuration`, `GET /api/v1/sensors/descriptors`, `GET /api/v1/dashboard/layout`, `GET /api/v1/virtual-sensors/configuration`, `GET /api/v1/profiles/catalog`, `GET /api/v1/automation/preview` | Denied | Read | Read |
| `POST /api/v1/history/climate-score`, `POST /api/v1/history/pid`, `POST /api/v1/history/recipe` | Denied | Preview | Preview |
| `POST /api/v1/automation/preview`, `POST /api/v1/profiles/bindings/preview`, `POST /api/v1/profiles/import/preview`, `POST /api/v1/sensors/redundancy/preview`, `POST /api/v1/configuration/restore/preview` | Denied | Preview | Preview |
| `GET /api/v1/ota/progress` | Denied | Core ID | Core ID |
| `POST /api/v1/control` | Denied | Local request | Control |

AP requests use `X-GROVA-Setup-Request: 1`. On the station interface,
protected Wi-Fi operations require `X-GROVA-Setup-Key`. Address changes
also require the current station IP as the HTTP authority. Direct control
requires `X-GROVA-Local-Request: 1`. The progress stream requires
`X-GROVA-Core` to match the controller. For control a supplied ID must
match, but clients may omit it. Browser origin checks cover protected
Wi-Fi requests, operational POSTs and the progress stream. Previews
evaluate supplied data without applying it.

## Broker and local recovery

The [generated broker ACL](../tools/founder_mqtt_acl.py) separates
observers, operators and controllers for each Core. Observers can read
availability, telemetry, virtual signals and acknowledgements. Operators
can also send commands. Controllers read their command topic and publish
their state. External publishers can write only the assigned input topic.
Those broker permissions do not grant or restrict HTTP access. The paired
profile also requires a signed command and disables external MQTT inputs.

## Approved local roles

The owner approved [SEC-001](founder-decisions.md#1-sec-001) on 18 December
2026 for individually authorized devices. The paired profile exercises
these roles. The regular development profile keeps its LAN access.

| Role | Approved scope | Acceptance example |
| --- | --- | --- |
| Viewer | Status, readings and history | Show trends and reject operating commands. |
| Operator | Viewer access plus operation of configured equipment, Pause and Resume | Allow explicit Resume only when all interlocks permit it. Reject edits to rules and safety limits. |
| Administrator | Operator access plus automation, safety limits, network and firmware management | Check the intended Core and the current revision. Preserve Pause during configuration restore. |

Apply permissions to the operation behind each web or MQTT command.
For example, a shared control endpoint can receive both a Resume request
and a settings change. Verify that unauthenticated requests cannot change
state. Account recovery must work offline with physical access to the
device. The lab profile uses physical USB pairing and authenticates each
request independently. Browser sessions and remote account management
are outside this experiment.

## Future command permissions

This contract maps the approved roles to the `cmd` values in the
[shared dispatcher](../src/controller/app.cpp). In the paired lab profile,
unauthenticated clients and Viewers may issue **no** control commands.
Administrators inherit Operator permissions. Unknown and disabled commands
stay unavailable to everyone. Founder development devices continue to use
the current access rules above.

The transport column describes today's `POST /api/v1/control` and MQTT
command paths. A role cannot enable an unsupported transport or override
an equipment assignment, deadline, revision check or safety interlock.

| Minimum role | Commands | Current transport | Scope |
| --- | --- | --- | --- |
| Operator | `set_rest_mode`, `stop_all` | HTTP and MQTT | Pause, explicit Resume or global stop. |
| Operator | `set_device`, `run_device`, `stop_device`, `set_fan_manual` | HTTP and MQTT | Operate configured equipment. PWM light brightness requires local HTTP with the current boot and revision. Stopping an automated device can pause the entire Core. |
| Operator | `apply_actions` | HTTP | Operate a group of configured manual devices at the reviewed revision. |
| Administrator | `test_output` | HTTP | Address a raw output for service. |
| Administrator | `configure_equipment`, `reset_equipment`, `restore_equipment`, `profile_phase` | HTTP | Manage assignments, rules, schedules and profile phases. Saving with plan start is still a configuration change. |
| Administrator | `repair_pump_budget`, `repair_fan_policy`, `usage_meter` | HTTP | Repair protection settings or change usage accounting. |
| Administrator | `sensor_profile` | HTTP | Scan ports, test, install or remove a local I²C profile, or reset an unreadable profile table while paused. |
| Administrator | `confirm_sensor_replacement`, `set_sensor_offset`, `reset_sensor_offsets`, `set_climate_inputs` | HTTP | Change sensor bindings or calibration. |
| Administrator | `save_virtual_sensor`, `delete_virtual_sensor`, `reset_virtual_sensors`, `restore_virtual_sensors` | HTTP | Manage computed signals. |
| Administrator | `set_targets`, `set_rtc_config`, `set_display_config` | HTTP and MQTT | Change climate targets, RTC or display geometry. Selecting a display controller requires HTTP. |
| Administrator | `set_manual_time`, `set_schedule_timezone`, `reset_climate_targets` | HTTP | Set time, change the schedule timezone or reset targets. |
| Administrator | `set_dashboard_layout`, `reset_dashboard_layout`, `set_history_retention` | HTTP | Change shared display or history settings. |
| Administrator | `set_mqtt_config`, `set_mqtt_inputs`, `restore_mqtt_inputs`, `set_ota_hostname` | HTTP | Manage connectivity and input bindings. |
| Administrator | `restore_setting` | HTTP | Restore one reviewed setting in saved Pause. |
| Disabled | `set_fan_auto`, `set_fan_policy` | None | Legacy fan policies are disabled. Configure automation through equipment settings. |

For `apply_actions`, review the whole list before acting. Only `stop`,
`switch`, `level` and `pulse` on eligible manual targets are in scope.
Reject overlapping targets and allow at most one pulse. For
`restore_setting`, require Administrator permission for both the wrapper
and the command generated from the selected setting.

The [offline CI check](../tests/controller/http_routes_test.py) compares
this inventory with the dispatcher, the grouped actions and the setting
translations. The [access policy](../src/controller/access_policy.h)
implements the role and transport checks for lab builds.

## Paired lab profile

[Prepare the certificate and build the paired image](founder-https.md#create-a-short-lived-identity)
with `GROVA_HTTPS_DIR` set. Check the USB fingerprint and look for
`access-lab.20261231.593` on the intended Core before the trial. Use a
dedicated board with loads disconnected. ArduinoOTA stays disabled.
Keep USB under physical control for updates and recovery. The separate
[signed OTA qualification](founder-signing.md) uses a different build.

### First access and recovery

1. Connect the local USB console at 115200 baud. Disable terminal
   logging. Wait for boot acceptance, issue `access pause` and check
   `status` for saved Pause and zero output duty. Finish any output test
   and resolve storage or boot errors before changing accounts.
2. With Wi-Fi active, issue `access pair 1 admin` **before browser
   setup**. A new board grants no remote access. The console prints
   `grova1` and a random 32-character password once after a verified
   write. Keep it private. The setup key is still required where listed
   above. Use the existing USB `setup` command for AP details.
3. Pair individual clients with `access pair 2 viewer` and
   `access pair 3 operator` as needed. HTTP and MQTT share eight slots
   numbered 1 through 8. Pairing an occupied slot replaces that grant.
   Check for `Access change verified` after every edit.

Use `access revoke 2` to remove slot 2. A lost password can be replaced
by pairing that slot again in saved Pause. If all grants must be removed,
`access reset CONFIRM` clears the entire access table, including the last
administrator and every MQTT key. Pair a fresh administrator over USB.
These operations affect only the access table.

The Core-bound `founder-access/clients` record contains HTTP credential
hashes and raw MQTT public keys. An invalid record or unconfirmed write
locks remote access. Check storage and verify a fresh load or use physical
recovery. The record checksum detects storage errors. Physical control of
the board and flash remains essential.

### HTTP checks

Use HTTP Basic over verified HTTPS with the username `grova<slot>` and the issued password
on every request, including the setup page. A well-formed request without
valid credentials returns 401 `ACCESS_REQUIRED`. An authenticated request
outside the assigned role returns 403 `ACCESS_ROLE`. A successful
`GET /api/v1/status` reports `X-GROVA-Role` as `viewer`, `operator` or
`admin`. The client cannot choose a role with a request header.
After setup, check the response headers on the isolated network. Set
`CORE_IP` to the verified controller address and enter the password
at the prompt.

```sh
curl --include --cacert "$GROVA_HTTPS_DIR/ca.pem" --user grova2 "https://$CORE_IP/api/v1/status"
```

Viewers and operators can GET the dashboard, both status routes, signals,
events, all five history routes, dashboard layout and profile catalog.
Operators can also POST the Operator commands above to
`/api/v1/control`. All remaining routes, including Wi-Fi, configuration,
diagnostics and previews, require an administrator. The interface,
origin and setup checks still apply. The dispatcher checks the decoded
command, including the setting selected by a restore.

### Prepare a paired MQTT command offline

Use a dedicated local OpenSSH Ed25519 key pair per sender. Keep private
keys outside the checkout. Install the Python dependency and print the
64 hexadecimal characters for USB pairing.

```sh
python -m pip install 'cryptography[ssh]'
python tools/paired_mqtt_command.py public --key "$KEY.pub"
```

Here `KEY` is the path to the dedicated private key. On USB in saved Pause,
issue `access mqtt 4 operator <public-hex>`, substituting the printed
value. MQTT accepts `operator` and `admin`. A broker observer needs no
command key. Configure a TLS broker with a trusted CA and valid controller
time. This profile ignores inherited plaintext broker settings, skips
external input subscriptions and drops unsigned input readings. It
rejects new external input mappings. Clear inherited mappings before
relying on a configuration that uses those inputs.

Set `BOARD` and `BOOT` from fresh status, preserving the exact `cube_id`
and 16 lowercase hex digits of `boot_session_id`. Prepare a single strict
UTF-8 JSON object in `command.json`. Include an allowed MQTT `cmd`, its
parameters, the same `boot_session_id`, a unique nonblank `cmd_id` of at
most 47 UTF-8 bytes and a positive integer `expires_at_s` in UTC epoch
seconds. Set a short future deadline. The Core checks its clock at dispatch.

```sh
python tools/paired_mqtt_command.py sign command.json --key "$KEY" --ask-passphrase \
  --board-id "$BOARD" --boot-session-id "$BOOT" --slot 4 --counter 1 \
  --output command.bin
```

Omit `--ask-passphrase` only for an unencrypted key. The
[tool](../tools/paired_mqtt_command.py) writes a new file without contacting
the broker. A separate authorized publisher must send its exact bytes to
`grova/v1/cubes/<cube_id>/command` over TLS with RETAIN off. Check the
acknowledgement and fresh controller state before deciding on a retry.

The maximum frame is 4096 bytes including the signature. The first line
is a 128-character lowercase hex Ed25519 signature followed by LF.
The signature covers the following ASCII line, its terminating LF and
the original JSON bytes, including any final whitespace.

```text
GROVA-MQTT-V1 <cube_id> <boot_session_id> <slot> <counter>
```

Use a strictly increasing decimal counter from 1 to 4294967295. The tool
encodes it as eight lowercase hex digits. It reserves counters per Core,
boot and slot in `KEY.counters.sqlite3` before publishing a file. Share
one database via `--state FILE` across senders or key changes for a slot.
The Core consumes a verified counter before command validation, even if
the command is denied. Revocation, replacement and resetting the access
table preserve the counter for the remainder of this boot. Gaps are safe.
If the previous value is unknown, begin with a new boot on the isolated
bench. Refresh status before starting the new sequence.

### Qualification limits

Run `python tests/controller/http_routes_test.py` for route and command
coverage and `python tests/controller/paired_mqtt_command_test.py` for
offline signing, byte preservation, key handling and counter storage.
After building the paired target and installing the libsodium, mbedTLS
and OpenSSL development headers, run `python tests/controller/check_paired_access.py` and
`python tests/controller/check_paired_network.py`. These tests use
disposable keys, a simulated network and the native application and broker
code. The [dashboard test](../tests/controller/check_access_ui.cjs)
covers role changes while the page is open. The
[loopback integration test](../tests/controller/mqtt_paired_interop.py)
uses a local TLS broker and a driverless peer to verify the command
and acknowledgement path.

On a designated board, still verify each HTTPS role and setup path,
signed delivery over TLS,
rejection without output or configuration changes, persistence across
reboot and offline USB recovery with loads disconnected. Production
approval and the regular LAN policy remain separate decisions.
