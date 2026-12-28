# Founder daily device plans — 2026-11-12

### Pausing an automatic restart

When a schedule is waiting for the clock or another startup condition,
the outputs can be off while a release is still active. From Founder .405,
choose **Alles pausieren** to cancel automatic resume. If the save fails,
choose **Pause erneut speichern**. After confirmation, the dashboard offers
**Betrieb fortsetzen** and allows maintenance actions that require Pause.

### Repairing pump reservations

When the pump budget cannot be read, the device overview offers
**Laufzeitkonto reparieren**. Pause operation and check controller time first.
The local `repair_pump_budget` command requires the current equipment revision.
From Founder .398, an unreadable operation record or Rest byte also blocks
budget repair and virtual sensor reset. Save Pause successfully before retrying.
If the existing ledger is valid after rereading it, the controller keeps its original
reservations. For a missing or corrupt ledger it reserves the full 86,400,000 ms
on each physical switch port. Founder .335 rejects a reserved duration greater than
one day or a UTC day outside the 32-bit epoch range, even with a matching checksum.
Founder .400 also rejects an incomplete pair of day and duration. Both fields
are zero for an unused port and positive for a charged port.
Repair exhausts the current UTC day on each port. When the checked record shows
a later representable reservation day for a port, repair exhausts that later day
on that port. Its allowance returns after the reserved day and the usual interlocks. A read or write failure keeps the
budget unavailable. Founder .329 preserves larger records and any record with
a complete newer version tag, including short records. A key whose length
cannot be determined also stays intact. No equipment configuration or plan ledger is rewritten.

### Next regular action

The Core searches the next 24 elapsed hours. Founder .288 accounts for
skipped and repeated local minutes in the configured timezone. A skipped pump
slot can appear at the first minute following the gap if its catch-up limit
permits it. A consumed repeated slot remains suppressed by the durable ledger.
For level schedules the preview compares the demands on both sides of the
clock change. The status field `next_action.days_ahead` gives the local date
offset (0, 1 or 2); a late-evening preview can reach the day after tomorrow
during the spring transition. Execution still checks the live interlocks.

The dashboard reads the per-port forecast from the same calendar evaluation
as the overview. Regular schedules remain visible on device cards during
Pause. The overview still shows that operation is paused. Browser clock
settings and duplicate device names do not affect the selected forecast.

### Daily pump runtime limit

In the pump assignment, **Tageslimit / Sekunden (UTC, optional)** accepts
0.001 to 86,400 seconds. Leave it empty to retain the existing per-pulse
cutoff. The field applies to manual, scheduled and sensor-triggered runs.
The controller charges the full requested duration before switching on.
An early stop, failed start or restart keeps that reservation.

The allowance is per physical switch output and UTC calendar day. The
equipment backup carries the limit in schema 7. Consumption stays on the
originating controller through ordinary saves, renames and restores. A new
UTC day supplies a new allowance. Missing time, a date older than the last
reservation, and unreadable budget storage block budgeted pulses. Fitting
a pump to a different port changes which port's allowance applies.
From Founder .416, conflicting budget key lookups block saving a new
daily limit even when no current device has a limit. Repair in Pause
rechecks the stored reservations before a new limit can be saved.

In status, `max_daily_runtime_ms` is the configured cap. For a readable
ledger, `runtime_budget_reserved_ms` belongs to `runtime_budget_utc_day`
(days since the Unix epoch). `runtime_budget_remaining_ms` is present
when the current day can be evaluated. These values measure authorized
switch time. Flow, dose volume and electrical cutoff require bench checks.

Status: installed and live-start verified on 2026-11-12 from source commit
`6dde7cb` on Founder MAC `7c:4f:ad:b7:f0:60`, IP `192.168.1.115`. Electrical output acceptance is still open (WAGO connectors not yet
soldered). Installed hardware observations remain in board-bringup.md.

## Simple local workflow

Choose **Geräte → Gerät hinzufügen** or start from a free connector
in the port map. A new switched or 0–10 V light requires an explicit
operating mode. **Manuell** saves an inactive plan. **Zeitplan** offers
an editable 08:00–20:00 window at 100 %. Check the times and level on the
review screen. Previously stored schedules keep their configured windows.
Choose **Pausiert speichern**. Setup leaves outputs paused and release
requires a separate action. The qualified 12 V PWM LED profile supports
manual control only where the Core explicitly advertises it.

Each generic assigned device has up to eight daily entries:

- Switched/0–10-V light, generic switch and DC/control fan: ON windows; outside
  the union the request is zero. Analogue windows also have a percentage.
- Pump and normally closed pulse valve: start time and bounded duration, never
  a continuous ON window. Existing per-profile/per-device runtime limits apply.
- The two native PWM/tacho fan ports retain their separate existing policy UI;
  this daily editor does not yet replace their control policy.

Schedules follow the controller's local timezone. Europe/Berlin is the default.
From Founder .418, conflicting lookups for the RTC policy, its legacy
flag or the timezone block automatic release. A conflicting RTC lookup
also prevents using the RTC calendar, even when an older setting would
enable it. A clean restart can read the original settings.
From Founder .425 a failed acknowledgement with the requested timezone
or RTC policy already in storage also invalidates clock readiness. A
clean reload checks the saved value. If the write was rejected and
the previous value is still confirmed, it remains usable.
In Pause, Settings can select UTC, Europe/London, America/New_York or Asia/Tokyo
as well. A change reinterprets the saved local clock times. Review the resulting
schedule before releasing operation. Pump daily runtime budgets continue to use
UTC. Windows may cross midnight; end 00:00 means midnight
and a 00:00–00:00 entry is serialized as 0–1440 for all day. Overlapping windows,
duplicate pulse times, invalid types, empty enabled plans and invalid durations
are rejected. The editor preserves unsaved drafts across status polling.

A due automatic pump pulse that exceeds the remaining UTC-day budget reports
`PUMP_DAILY_LIMIT` in equipment status. A lost budget store or an earlier UTC
day reports `PUMP_BUDGET_STORAGE` or `PUMP_BUDGET_CLOCK`. The sensor-rule
diagnosis uses the same code for an otherwise eligible pulse. The reason clears
when the next control pass has no blocked pulse. The dashboard displays the
commanded output and its blocking reason separately from the run journal.

## Save and restart behavior

Configuration and plans share one validated, revisioned NVS configuration blob.
Existing configurations without plans remain manual. Size is checked against
the same 4096-byte bound on save and reload. A successful write precedes mapping
replacement. While editing an active system, Save first pauses all operation,
saves configuration, then enables the explicitly selected plans. Lost ACKs are
reconciled from revision/status; POST requests are not repeated automatically.
A failure or power loss before the final enable acknowledgement can leave the
operation paused; the UI must confirm its actual state.

Boot always preinitializes outputs OFF. The desired pause/release setting is
retained instead of being overwritten at every boot. A checksummed application
intent record AND an explicitly saved Rest release must agree; missing or corrupt
intent/Rest records cannot implicitly arm a plan. Only a previously released
system with enabled plans, valid RTC/NTP time, ready storage/output drivers and
no provisioning/OTA interlock is automatically released. An explicit Pause or
Stop all stops outputs before writing both Pause records, then clears the saved
manual fan requests. Either successfully saved Pause record blocks automatic
release. From Founder .411, a storage fault that makes equipment settings
unavailable and stops operation also triggers both Pause writes before
the application control pass ends. If neither record can be updated,
the previous release can survive a power loss. The command reports failure when any required write fails.
Before a fresh release from Pause, Founder saves the Rest gate as paused,
clears the saved manual fan requests, writes Run intent and commits the Rest
release. Power loss before either Pause record commits can leave the previous
release in storage. A malformed operation intent keeps the controller in
Pause. Saving Pause explicitly repairs that record when storage is writable.
From Founder .423 a failed write of the final Rest release triggers a
check that Pause is still stored. If that cannot be confirmed or the
release readback fails, the controller saves an independent Pause intent. The write can have taken effect
even if the storage call returned failure. A failed compensating write
can still leave the controller without a durable Pause.
From Founder .414, an open Rest gate with no operation record or a Run
record with no Rest gate requires a confirmed Pause before equipment
repair. This includes a transient lookup failure. A mandatory Pause on
a fault reset also revokes the visible Run record if Rest is missing.
A blank controller with neither record retains its initial setup path.
From Founder .422, both records also receive a second presence check
after a negative lookup. A conflicting result blocks automatic release.
A validated Run found only on the second lookup can still be revoked
after a fault reset. These checks do not cover permanent loss of both
records or a complete storage outage.
Founder .279 records the equipment revision and fingerprint, timezone and a
fingerprint of the stored named-sensor registry. A different registry (even
at the same revision) revokes the release before automatic operation. A
pre-.279 release with a named automation source requires a fresh release.
Older releases without named bindings migrate when normal resume succeeds.
If either Pause write fails while revoking a mixed registry, the other
durable Pause record keeps the next boot paused even after restoration of the
original registry. A fresh release is required.
The 24-hour preview lists upcoming regular slot boundaries. Startup and
override delays use the current second of the minute. A boundary exactly
at lock expiry is eligible. Deferred execution within a slot and catch-up
remain subject to the live control loop.
No valid time means planned outputs stay OFF. A router outage alone
does not prevent plans when saved WLAN credentials and valid RTC time exist.

Automatic release is eligible after a recognized power-on, external,
software, deep-sleep or SDIO reset. An unknown or fault reset revokes
the saved release and enters Pause.

## Pump execution and interruption

A dedicated checksummed NVS ledger holds a monotonically increasing date/minute
high-water mark per device slot. It is written BEFORE a planned pulse can drive
a GPIO. An interrupted or uncertain start stays consumed; neither reboot,
repeated loops, saved-plan edits nor a backward clock step repeats that event.
A ledger write/read failure blocks operation and turns outputs off.

Missed-event handling is selectable per pulse device: skip (default), or catch
up once within 5/15/30/60 minutes. Only the latest due occurrence is considered;
there is never a queue of accumulated doses. Previously consumed/started,
skipped or uncertain events are not repeated. This also applies when resuming
from Pause, so the UI explicitly exposes the catch-up choice. Occurrences before
plan creation are excluded. Enabling or widening catch-up starts a new
eligibility window at the minute the change is saved. A change at 08:10
cannot authorize a previously missed 08:00 pulse. Narrowing or keeping
the same window preserves the old baseline for otherwise unchanged plans.
A later baseline survives a clock rollback. If time is unknown at setup
or when widening the window, the first valid running clock establishes
the baseline. From Founder .409 an explicitly
stored timed-plan baseline must identify a possible calendar day or
carry the waiting-for-time sentinel. Zero and invalid days block release
until the assignment is repaired and explicitly released. This does not guarantee a crop receives a
missed dose after a long outage or a short catch-up window.

From Founder .476 a timed start rechecks the clock after storage.
A scheduled occurrence must still be the latest one and inside its
catch-up window. A newer slot needs its own reservation. A sensor
request is tied to the minute in which its conditions were evaluated.
A backward step during reservation blocks a clock-dependent start,
including a manually requested pulse with a daily budget. An aborted
start leaves the event and any charged runtime consumed.

The version-2 checksummed journal separately stores reservation, command start,
normal completion, explicit interruption, uncertain restart, rejected start and
skipped event. Name/output, scheduled date/minute, requested duration and command
timestamps are saved. Completion requires the software output to be off after
its monotonic deadline and a successful final journal write. A reboot with a
reserved/started record becomes INTERRUPTED_UNKNOWN, never COMPLETED, and has
unknown elapsed time. GPIO commands are not proof of actual water delivery.
A failed reservation never starts the output; failed start/completion writes
force OFF and a blocked state. The legacy high-water ledger migrates without
inventing successful runs (LEGACY_UNKNOWN). Only the last planned event per
logical device slot is retained, not an unlimited log or manual-run history.

From Founder .481 the next planned or sensor pulse must also clear the
highest consumed minute on its physical switch port. Sensor cooldown uses
the later recorded time from that port and the logical slot, with the
currently configured duration. A saved slot swap, Pause, or restart does
not clear the port guard. Manual event IDs still belong to their slot.

From Founder .510 a sensor start also waits for the full configured
off interval on the monotonic boot timer. The firmware records the
most recent observed stop or interruption of a scheduled or sensor
pulse for its slot and port. Moving the wall clock forward cannot
shorten either interval. A delayed observation of the stop can extend
the wait. On restart only the persisted UTC and minute guards and
the ten-minute boot lock remain. The board cannot measure elapsed
time without power from the boot timer.

Schema 2 remains the normal journal. If replacing a slot record would
lose a port's minute or timestamp, schema 3 appends three pairs of
high-water marks and a checksum over the whole record (28 extra bytes).
Both checksums and the exact length must match. An incomplete pair blocks
release. The next write returns to schema 2 when the slot records again
cover all port guards. Older firmware cannot read schema 3 and will keep
operation paused. Preserve the journal and use a compatible build for
recovery. An upgrade can use only the port evidence still present in
schema 2. Schema 1 has no port identity and retains its slot guard.
See the [OTA reader check](architecture.md#compatibility-with-displaced-pump-guards)
before changing firmware with a schema 3 journal.

From Founder .415, a missing schedule or manual event journal prompts a
second key lookup during startup. Conflicting results block release and
preserve the bytes for a later clean restart. Two negative results still
represent an unused journal. A permanently lost record cannot be
distinguished from first use by these checks.

From Founder .392, the controller checks the calendar day of each nonzero
schedule token before loading or migrating the journal. Schema 2 also
requires a token for every recorded run, a nonzero duration for nonlegacy
runs and a command start time for STARTED and COMPLETED. Founder .399
also requires a nonzero recorded time for nonlegacy runs. This preserves
the sensor cooldown check when the clock becomes available after boot.
Founder .410 also requires the recorded time to be at least the command
start time. The writer retains the later timestamp if the clock moves back.
From Founder .407, an empty slot cannot contain run details. A migrated
legacy slot carries only its token and the LEGACY_UNKNOWN state. Invalid
records keep the controller paused and block release. The original journal stays
in storage for diagnosis.

Pump boot lock remains 10 minutes; max runtime is 10 seconds or a lower saved
limit. The existing timer ISR cutoff bypasses the normal app loop. This is not
an independent external hardware cutoff and cannot guarantee safety under every
MCU or MOSFET failure. Flow/dry-run/water-level/current/thermal feedback is still
absent. Do not select a generic switch to bypass timed pump protections.

## Validation

- Pure schedule tests: exclusive end boundaries, multiple windows, overlap,
  midnight/all-day windows, duplicate events and duration limits.
- Production app/output tests: time unavailable, automatic light start/stop,
  durable global pause, invalid edits, missing/corrupt ledger and write failure.
- A simulated backward wall-clock step during a pulse preserves its
  monotonic cutoff and prevents a replay when the scheduled minute repeats.
- Separate host processes with shared NVS bytes: restart during a reserved pump
  pulse never replays it; next scheduled event runs; paused system stays paused.
- Browser workflow: fixed 12-V port → light → two periods → save → reload,
  overlap rejection, active edit with pause/save, deletion, pulse-only pump UI,
  no hardware requests and mobile layout.

Physical scheduler switching, real cutoff timing, DST transitions on the board,
long outages and measured flash-power-loss atomicity remain unaccepted.

The additional restart tests cover missing/corrupt operation intent and a failed
first Rest-release write. Neither may arm outputs after reboot. The shared Rest
store now writes an explicitly requested first value even if it equals its
default, so an acknowledged release has a real persistent record. Legacy host
lifecycle and WLAN tests still pass.


Additional validation covers: durable completion across a fresh process,
simulated power loss immediately after reservation and before GPIO, failed
start/completion journal writes, explicit interruption without replay, migration
of version-1 history without claiming completion, year/leap-day rollover and
persisted catch-up choice / uncertain-run presentation in the browser.
