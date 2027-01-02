# Founder device assignment

## Zone ownership

The profile preview resolves a zone into existing device slots and
sensor bindings. Each occupied output belongs to one slot. Named zones
can contain several slots, including both fan ports. A second claim
on the same channel, including a switched companion, rejects the
configuration before any zone is installed. The same policy applies
after a paused restore. Normal demand arbitration stays within a slot.

Overview distinguishes **Entwurf** from **Gespeichert**. Rule demand
is a controller request. Use the applied output readings and independent
measurement for actual load operation. Removing a device, changing
its profile or leaving automatic mode drops its association in the
editor. Back up the assignment before editing. Earlier firmware cannot
read schema 9 zones. [Block rules](rule-blocks.md) require schema 10,
including when they share an assignment with zones. Keep a compatible
backup before changing versions.
The existing 12 KiB configuration limit still applies.

## Current web interface

- On a new, paused Core, open **Overview** at `/`. Select the detected
  sensors to inspect readings, **Set up Core** to assign devices, or
  **Show readings only** for a monitor. This last choice belongs to the
  Core ID in this browser at this address. If local storage is blocked,
  the choice lasts for the open page. Reopen setup under **System**.
- Live readings, **Next action** and device status appear together on
  **Overview**. Current warnings stay above the view. Open **Details**
  below the calculated climate to inspect memory or the last warning
  recorded in the log. The two widgets retain their own visibility
  settings in saved and imported layouts.
- In **Devices**, choose **Add device** and select a pump, light, fan
  or pulse valve. Check the label for DC voltage or the data sheet for
  the control input. Unknown values do not select a port. A matching
  port type alone cannot establish electrical compatibility. Check current
  draw, supply voltage and wiring separately.
- When a calculated dew point is missing, use **View sensor** to inspect
  the affected input or **Check sources** to review the bindings. A card
  can show a reading from another port.
- The wizard excludes occupied ports including companion supplies. If
  no matching port is free, it identifies known owners and power feeds.
  Alternatively open the DC022B port map and select a free connector or
  edit an existing assignment. Choose the operating mode, check limits
  and review the device and output before saving.
- Under **Sensor control**, select **Build a rule with blocks** to combine
  up to six thresholds using AND or OR. Set separate Then, Else and missing
  input actions. Local test values stay in the block editor. Review and
  save in Pause before releasing the assignment. Timed outputs retain
  their pulse and cooldown editor.
- **Back** keeps the draft when you choose the same port and profile.
  A condition keeps its preview or save setting and follows its rule if
  you change priorities. Changing the source or removing the referenced
  rule requires a new selection. Other branches stay in place.
- If saving requires Pause, the wizard waits for a new status request
  after the Core accepts Pause. Check the draft and the current Pause
  state if the connection drops or the configuration changes in between.
- Expand a device on **Overview** to see the history link when its port
  has recorded data. Earlier samples belong to the port and may predate
  the current assignment. Use **Sensors** for individual sensor histories.
- A new device gets one controller port. A 0–10 V output supplies the control
  signal and the connected device is powered separately. Existing paired
  assignments remain recognized and retain their original power port.
- **Saved rules** explains each request or warning before listing its
  source, target, band and hysteresis. A strict limit only triggers above
  or below its value. Hysteresis and delay can keep a previous state active.
  Normal requests follow the configured policy and conditions.
  **Rule diagnostics** lists the individual contributions. A fan can have
  different values for requested output, applied command and measured rpm.
  **Simulate saved rules** requests a demand preview from the Core. It
  neither tests operating interlocks nor changes the outputs.
- On .569, the editor, setup wizard and equipment restore check the next
  status against the submitted devices and both fan ports. Confirmation
  requires the same Core and boot, exactly one revision advance, confirmed
  Pause and zero output commands. A restore also checks the virtual sensor
  revision. A different change by another client leaves the draft open.
  A matching readback confirms the saved state. It cannot identify which
  client submitted identical settings. **Go to overview** keeps the outputs
  paused. Check schedules and automatic rules before releasing them.

The following dated engineering notes also describe earlier UI workflows.

Status: manual controls and persistent daily device plans are implemented.
Physical output acceptance remains OPEN. See [daily plans](scheduling.md)
for the current save/resume and pump-execution contract. The plans/journal are
installed from `6dde7cb`; no physical output/load acceptance has been performed.

## Separation of responsibilities

1. Board profile: pins and electrical output capabilities, without application roles.
2. Device catalog: supported connection types, commands and protection limits.
3. Assignment: a named device owns one compatible output (optionally two for light).
4. Device implementation: translates validated requests into protected outputs.
5. Daily planner: supplies window setpoints or durably reserved bounded pulses.
6. Future sensor/phase automation can supply the same abstract device requests.

The switched 5 V and 12 V channels can support the same device functions. Their
supply voltage must match the actual load; assignment never converts voltage.
For example, a 5 V DC pump uses `OUT5_1`, while a 12 V DC pump uses `OUT12_1`
or `OUT12_2`. Both use profile `pump` and the same timed pump implementation.
These are low-side switched DC connections, not mains relays or arbitrary power
supplies. Verify connector polarity, common ground, inrush, flyback protection,
per-output and total current limits before connecting a real load. Current
ratings are deliberately reported as unknown until the hardware limits are verified.

0-10 V outputs provide a control signal, not device power. External equipment
must have a compatible 0-10 V input and suitable external supply. A 0 V request
is not proof that its motor or light physically stops; verify the equipment's
minimum-speed / dim-to-off behavior. No measured output-voltage or load-current
feedback is available in this implementation.

## Implemented catalog

| Profile | Equipment | Compatible connection | Behavior / additional protection |
| --- | --- | --- | --- |
| `pump` | DC pump | Switched 5 V or 12 V | Timed pulse only, boot lock 10 min, maximum 10 s (configurable lower), persistent recent event IDs |
| `valve_pulse` | Monostable, normally closed DC valve | Switched 5 V or 12 V | Timed pulse only, maximum 10 s (configurable lower), persistent recent event IDs |
| `light_switch` | DC light | Switched 5 V or 12 V | Boolean on/off |
| `light_pwm_12v` | 12 V LED explicitly rated for supply PWM | Qualified 12 V port only, none enabled on .556 | Local manual brightness 0–100%, immediate off at zero |
| `light_0_10v` | Light with compatible dimming input | 0-10 V | 0-100%; optional exclusively assigned 5/12 V power output; power on before setpoint, setpoint zero before power off |
| `fan_switch` | DC fan | Switched 5 V or 12 V | Boolean on/off; no tacho feedback |
| `fan_0_10v` | Fan with compatible control input | 0-10 V | 0-100%; no tacho feedback |
| `switch` | General DC switching load | Switched 5 V or 12 V | Boolean on/off; no pump, thermal or load-specific protections |

This is a finite catalog of implemented behaviors, not a claim that every
possible electrical load is supported. Do not select a general switch to bypass
pump/valve protections. Heaters, humidifiers, latching valves, reversing motors,
and 0-10 V pumps are not selectable native profiles yet: their required feedback,
failure handling and protections must be defined and implemented first.
The two dedicated PWM/tacho fan connectors retain the existing fan service and
its controls. They are not interchangeable with the switched or 0-10 V outputs.

### LED-001 port qualification

On Founder .556 the [board qualification](../include/boards/led_pwm_qualification.h)
has no approved channels or frequency. The standard catalog stays at seven
profiles. A request, backup or old light assignment cannot enable PWM.
The [Core S3 schematic](hardware/core-s3/SCH_Schematic1_2026-11-01.pdf)
dated 1 November 2026 matches the supplied copy byte for byte.

| Candidate | S3 GPIO | Schematic low-side stage | Proposed LEDC channel |
| --- | ---: | --- | ---: |
| `OUT12_1` | 4 | CN1, Q1/Q2, R3/R5, D1 | 4 |
| `OUT12_2` | 6 | CN8, Q5/Q6, R37/R39, D3 | 5 |

The drawing shows two parallel AOD4184A devices per port, a 100 Ω gate
resistor, 10 kΩ pulldown and indicator branch. The [prototype photo](hardware/core-s3/photos/core-s3-board.jpg)
shows two 12 V terminals. It does not establish the fitted revision or
parts on either current board. The RTC part number is also unconfirmed
and does not enter this output mapping.

The pinned S3 Arduino HAL maps each channel pair to one LEDC timer.
The [fan driver](../src/modules/fan_hw_driver.cpp) uses 0/1 on timer 0
at 25 kHz, 8 bits. The [0–10 V outputs](../src/controller/outputs.cpp)
use 2/3 on timer 1 at 5 kHz, 12 bits. LED-001 uses the vacant 4/5 pair
on timer 2 with the same XTAL source, initialized only on first demand.
The pump cutoff uses general-purpose timer group 1, timer 0. GPIO 5
is the 5 V switch. No LED request may claim it.

Before enabling either port, match the PCB revision, fitted MOSFETs
and gate network to the drawing. Under a documented PWM-rated load
measure gate drive and load waveform, qualify frequency, current,
switching losses and temperature. Scope zero, both ramp directions,
Pause, startup/reset, OTA and fault stops for unintended pulses.
Keep unverified or failed ports disabled. The original on/off
observations stand independently.

### Manual LED control

Only an explicitly qualified port advertises `led_pwm_12v: true` in
`output_capabilities`. In Pause assign `light_pwm_12v` with `voltage: 12`
and manual mode. The existing German/English device card sends integer
`percent` via [set_device](api.md). No schedule, sensor rule, switched
power companion, MQTT setpoint, group or encoder start is available.
The stored mapping contains no brightness. No schema change is required.

Positive targets ramp by one percentage point per 10 ms of elapsed time,
starting with one step immediately. The loop can skip intermediate steps.
Zero, Stop, reassignment and interlocks cancel the target and disconnect
PWM immediately. A driver failure also latches the affected port off
until reinitialization. Clearing a block never replays a level.
`requested_percent` is the target and `applied_percent` is the commanded
level. Runtime counts positive drive time. Fixed-rate consumption estimates
exclude variable LED loads.

## Assignment and manual controls

The local web app has five device slots with name, profile, output and load
voltage. Timed profiles can lower the runtime limit. Compatible outputs are
filtered in the form; the firmware independently validates every request.
Assignment is saved only in Rest Mode and only via the local control API.
The complete mapping is validated for duplicate slots, duplicate output claims,
output type, voltage and profile limits, then saved as one versioned NVS record.
Only a successful save replaces the active mapping; reassigning first turns outputs off.
The UI pauses before save and explicitly enables selected plans afterwards. A reboot
restores mapping and may resume enabled plans after readiness/time checks; manual
ON requests are not replayed. Explicit Pause remains durable.
Invalid stored mappings leave every channel unassigned and report a settings error.

From .491 the browser binds manual start and setpoint commands to the
displayed boot and equipment revision. A changed assignment invalidates
the old control even if the slot ID still exists. Check the new assignment
before retrying. Explicit device stops remain available across changes.

Device commands are `set_device`, `run_device`, `stop_device`. Timed starts require
`runtime_ms` and a unique `event_id`; they cannot be prolonged by sending a
normal on/set command or another start while running. The last 16 accepted
slot/event pairs are reserved in NVS before energizing, including across reboot.
From Founder .393, loading this history checks the write position against
occupied slots, validates each stored ID and rejects duplicate slot/event
pairs. The same ID on different slots remains valid. A malformed history
blocks release and is preserved for diagnosis. Once 16 newer pairs have
been accepted, the oldest pair no longer has replay protection. Remote commands
still require unique command identity and synchronized, unexpired deadlines;
remote timed starts additionally require deadlines within 60 seconds.

From .569, Pause and `stop_all` clear the switched, analog and PWM
outputs before recording interrupted runs. If a manual reservation
leaves the shared event journal or its presence marker unverifiable,
the Core stops all loads, revokes the release and attempts to persist
Pause in the same control pass. Check `pause_save_failed` before relying
on persistence. A fault confined to the pump budget still blocks the
affected timed demand while unrelated loads can continue.

From .472, a timed start with an expiry rechecks the clock after
reserving the event and any daily charge. A missing clock, a step back
before the dispatch sample or reaching the expiry prevents the start.
Scheduled and sensor pulses also require a usable clock at that point.
A daily charge can only fund a start on its original UTC day. Failed
starts keep the reservation. A manual pulse without a deadline or
daily limit retains its existing clock-independent behavior.

From .473 a sensor-triggered pump resolves the cached inputs again
after reservation. All rule inputs must still be valid, with the same
values and selected sources. A newly selected fallback needs a new
evaluation. This check issues no sensor request and does not advance
hysteresis or delay state. A later demand must pass the existing
cooldown, minute and daily guards.

### Local action groups

From Founder .456 a local `apply_actions` control request contains exactly
six fields. Supply `cmd`, a new `cmd_id`, `boot_session_id`, the current
equipment `expected_revision`, a synchronized `expires_at_s` up to 60
seconds ahead and an `actions` array. The existing local control headers
apply. MQTT is excluded. Use the ordinary global stop for emergencies.

Supply one to seven rows. Each row has a `kind`, a nonempty `targets` list
and only the arguments in the table. Targets are assigned manual slots
`dev1` through `dev5` and enabled manual fans `FAN1` and `FAN2`. Group
membership lasts one request. A slot may appear only once across all rows.

| Kind | Arguments | Permitted members |
| --- | --- | --- |
| `stop` | None | Any manual member |
| `switch` | Boolean `state` | Switched devices |
| `level` | Integer `percent` from 0 through 100 | Variable analog devices or PWM fans |
| `pulse` | Positive integer `runtime_ms` and unique `event_id` | One timed member, at most one pulse per request |

The controller checks all members before issuing any demand. Execution
follows slot order within each phase, first stops, then continuous demands,
then the timed start. The ordinary journal and configured daily runtime
limit apply to that start. A refused list cannot apply a valid subset.
Requests reaching dispatch can consume a command ID even on failure.

Driver and storage writes cannot be atomic. An execution failure requests
global Pause, including unrelated equipment. `ACTION_FAILED` reports
confirmed Pause and `SETTINGS_STORAGE` reports unconfirmed Pause. Inspect
the actual outputs, saved Pause and reservations after either failure or a
lost reply. Never replay the list automatically. No group persists or starts
on boot. These semantics have only been exercised with simulated drivers.

### Output protection

All profiles inherit output ownership and Rest/setup/OTA interlocks. A shared
1 ms hardware timer (group 1 / timer 0, reserved in the Founder target) clears
switched GPIOs at timed deadlines without relying on the application, Wi-Fi,
HTTP or MQTT loop. Failed timer/PWM initialization blocks output activation.
This is firmware protection, not an independent electrical watchdog or proof
against complete MCU failure. Actual cutoff latency and load behavior need
measurement on the real board. Safety/water input semantics are not implemented;
there is no claim of dry-run, flow, reservoir or overtemperature detection.

Assigned channels cannot be driven or stopped through raw output commands.
`test_output` is a local-only commissioning command for unassigned channels;
the old generic `set_output` command is rejected. The UI marks these as free
output tests. Test them without protection-dependent loads. The device catalog,
capabilities, assignments, applied state, remaining pulse time and blocking
reason are available in the normal status response.

From Founder .486 use one target and one demand per request. Device
commands take `id`, while `test_output` takes `output`. The command
rejects both targets together or a target containing a NUL. Provide
either `state` or `percent` for a continuous setting or raw test.
Reserve `runtime_ms` and `event_id` for `run_device`, which rejects
both continuous fields even when false, zero or null. Use `stop_device`
or `stop_all` for an explicit stop.

## Validation

Production C++ tests cover voltage/type mismatches, duplicate claims, mapping
write rollback and reload, active-state remapping rejection, raw bypass denial,
pump boot lock and runtime limit, event write failure, replay rejection after
reload, timer cutoff without an application loop, explicit stop, composite
light power sequencing outcomes, Rest shutdown and corrupt stored mapping.
A separate process tests timer initialization failure. Browser simulation uses
the production status JSON and checks device selection, payloads, draft retention,
assigned-channel lockout, pulse start/stop and mobile layout.

Pending hardware checks: 5/12 V load compatibility and current limits, physical
pulse cutoff, every channel's off state through reset/setup/OTA, 0-10 V range
and zero behavior, optional light power switching, and actual device-specific
failure behavior. These tests do not close the separate first-board checklist.

## General board UI (2026-11-12)

The ESP web app has three views: overview, devices/sensors and settings. Overview
shows named device cards (including the two existing dedicated PWM fan controls)
and current measurements with readable labels. Controls expand per device;
timed durations are entered in seconds and converted to integer milliseconds.
Assignment is edited separately, with unoccupied slots collapsed and only fields
relevant to the selected profile visible. Supported I2C sensors are listed with
readiness and their actual mux channel number (0..7; system bus separate).

WLAN, clock and display are settings. MQTT, existing fan rules/targets and raw
output diagnostics are under Advanced. No fixed grow phases or application-wide
modes are presented on the overview; daily plans are now available; sensor/phase automation remains deferred.

The UI calls the existing Rest interlock "Ausgänge gesperrt". Internal Rest
storage and `set_rest_mode` API stay compatible. Every lock/release request also
clears both saved fan demands to manual zero; releasing must not implicitly
resume a previous fan setpoint or rule. Existing fan rule configuration remains
stored and can be explicitly selected under Advanced after release. If saving
the cleared demands fails, release is rejected and the board stays locked.

`stop_all` cancels assigned-device requests, switches off all generic output
channels (including free commissioning channels), saves both fans as manual zero
and forces the fan drivers off. It durably enters Pause, preventing a plan from restarting a stopped device.
A failed fan-mode save falls back to the lock. It is not an independent electrical
emergency stop and does not certify a physical fan stop at zero PWM.

When the browser cannot refresh status, activation, assignment save, release and
global stop are disabled and the output state is marked unknown. Previously
received values may remain visible; the UI does not claim that a communication
failure stopped the physical loads.

Validation: production Founder API/driver tests cover global stop, saved fan
zero demands, release without restarting old requests and fail-closed storage
errors. Desktop/mobile browser simulation covers navigation, assignment payloads,
profile-specific hidden fields, draft retention, timed start in seconds, global
stop, assigned output lockout and loss-of-connection controls. No hardware was
flashed or physically tested by these checks.

## Fixed output occupation (2026-11-12)

The latest editor replaces arbitrary device-slot selection with the real board
connectors, in this order: 12 V output 1, 12 V output 2, 5 V output, the two
0-10 V outputs, and both dedicated PWM/tacho fan connectors. Each connector has
an occupation checkbox. Only occupied connectors show device properties.
Electrical voltage and connection type cannot be edited or reassigned: the
client derives `voltage` / `power_voltage` from the board capabilities, and the
firmware still independently rejects incorrect voltage, type or duplicate claims.
Compatible device profiles are filtered by that fixed connector's capability.

Occupation is configuration, not an on command. Edits require the output lock.
Unchecking a connector hides its properties in the draft. After **Belegung
übernehmen** saves successfully, its device disappears from the overview and
its assignment is removed persistently. A failed save preserves the previous
active configuration; merely toggling or navigating never applies an unsaved
draft. Unchanged device IDs are preserved internally when saving, while newly
occupied connectors receive free internal IDs; these slots are no longer user
choices. Runtime limits are entered in seconds and transmitted as milliseconds.

Optional switched power for a 0-10 V light still consumes a real 5/12 V connector.
That connector is visibly linked to the controlling 0-10 V device and cannot be
independently occupied; its voltage also comes from board metadata. Removing
the control-device assignment releases its paired power connector.

PWM fan occupation and names are persisted in the same atomic configuration
record as the other assignments (`fan_ports`: two enabled/name objects). The
fan control implementation remains the existing PWM/tacho service. Disabled
fan ports are hidden on the overview and reject positive manual, auto and
policy commands. Zero/stop requests remain possible. An older configuration
without `fan_ports` restores both as unoccupied; the user must explicitly occupy
connected fans. A config command omitting `fan_ports` preserves the currently
loaded fan-port assignments. No additional hardware interface is introduced.

Validation: production host tests cover fixed voltage/type enforcement, native
fan activation/deactivation, disabled-port command rejection, durable reload and
failed-save rollback. Browser simulation covers all seven fixed connectors,
absence of voltage selectors, correct 5/12 V payloads, optional power reservation,
removal only after successful save, new assignments, named PWM fans, disabled
editing while unlocked and mobile layout. Physical acceptance stays open.

## Interactive enclosure view (2026-11-12)

A simplified, inline SVG view follows the user's DC022B enclosure export: five
WAGO output connectors across the top, OLED and encoder below, connector tray
and eight grouped I2C sensor ports on the lower left, and the two PWM fan ports
to its right. Source references are the supplied `Export_Steuerung` README,
render metadata (orthographic, WAGO top), and 1024/2048 top-view PNGs, supported
by the labelled PCB image in the shared Onshape design chat. The CAD files and
reference renderings were not changed or embedded as large firmware assets.

The model is a visual navigation aid, not a dimensioned wiring reference.
Selecting an output filters the existing fixed-connector editor; selecting
Sensors shows the shared sensor list. Display opens display settings. ADC1/2,
1-Wire, RS485, UART and safety/water contacts show their unavailable status,
without creating new interfaces or claiming a protective implementation.
Encoder identifies existing hardware navigation rather than a generic output.
There is no top-view power-input control: the DC jack is at the back of this
enclosure variant and is not a software-switched output.

Occupied outputs (including linked power companions) have a status marker;
selection and keyboard focus are highlighted separately. SVG connector targets
are accessible by Enter/Space, with a labelled dropdown and an All Connectors
list fallback for small screens. Selection does not send a control command or
alter unsaved device properties. Occupation colors describe saved configuration,
not measured electrical output or automatically detected loads.

Browser checks cover individual output filtering, placeholder interfaces, shared
sensors, keyboard/dropdown selection, no control requests on map navigation,
existing assignment/removal/storage-error behavior and mobile page width.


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
