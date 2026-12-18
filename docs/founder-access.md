# Founder access and permissions

SEC-001 · 18 December 2026 · Founder .541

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

## Proposed roles for an owner decision

This proposal is inactive. It changes no route, saved setting or
commissioning step. If the owner chooses individual authorization, the
decision must cover command intent as well as HTTP method.

| Proposed role | Intended scope | Acceptance example |
| --- | --- | --- |
| Read | Status, signals, history, events and dashboards | Read trends while a control command leaves settings and outputs unchanged. |
| Operator | Read access, previews and approved operation of configured equipment | Pause or stop equipment. Reject changes to wiring, access and network settings. |
| Administrator | Operator access, configuration export and restore, commissioning and update management | Check the intended Core and the current revision. Preserve Pause on restore. |

Before adopting roles, decide who can resume operation, change automation
limits and recover a lost administrator account offline. Both the web and
MQTT command paths need the same decision for each operation. Verify that
an unauthenticated request cannot change state and that legitimate access
and local USB recovery still work. Pairing and session management remain
deferred.
