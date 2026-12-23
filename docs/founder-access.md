# Founder access and permissions

SEC-001 · 23 December 2026 · Founder .564

The [local access decision](architecture.md#founder-local-access-decision)
allows operational access to clients on the reachable LAN. The controller
has no individual HTTP accounts or role checks. A matching request header
identifies a local request or its intended controller. It cannot establish
the person's identity.

## Current HTTP access

The columns describe which interface may dispatch a request. An allowed
request can still fail validation or an output interlock. Setup means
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
Those broker permissions do not grant or restrict HTTP access.

## Approved local roles

The owner approved [SEC-001](founder-decisions.md#1-sec-001) on 18 December
2026 for future individually authorized devices. Development devices keep
the current LAN access above. The roles are inactive in Founder .564.

| Role | Approved scope | Acceptance example |
| --- | --- | --- |
| Viewer | Status, readings and history | Show trends and reject operating commands. |
| Operator | Viewer access plus operation of configured equipment, Pause and Resume | Allow explicit Resume only when all interlocks permit it. Reject edits to rules and safety limits. |
| Administrator | Operator access plus automation, safety limits, network and firmware management | Check the intended Core and the current revision. Preserve Pause during configuration restore. |

Apply permissions to the operation behind each web or MQTT command.
For example, a shared control endpoint can receive both a Resume request
and a settings change. Verify that unauthenticated requests cannot change
state. Account recovery must work offline with physical access to the
device. Preserve local USB recovery. Pairing and session management
remain deferred.

## Future command permissions

This offline contract maps the approved roles to the `cmd` values in the
[shared dispatcher](../src/controller/app.cpp). On a future paired device,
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
translations. It checks the permission design only. Live role enforcement
and physical offline recovery remain open.
