# Virtual climate readings

The overview shows air VPD, dew point and absolute humidity under **Berechnetes
Raumklima** and identifies their input sources. Automatic mode uses one
sensor when the selected temperature and humidity measurements share a source.
Under **Messquellen ändern**, choose a temperature and humidity source
independently, then select **Messquellen übernehmen**. The controller saves
both assignments together. A disconnected source stays selected and its
dependent values become unavailable. Choose **Automatisch wählen** to reset
both assignments. This setting changes the preview.
Device rules use their own configured sources.

The status API includes two additional pressure values for the overview.

## Named virtual climate sensors

The sensor editor names saved rules and dependent virtual sensors when
deletion is blocked. A rule using a dependent sensor is listed only if
its selected quantity uses the reference being edited.

Open **Sensoren → Virtuelle Klimasensoren → Sensor hinzufügen**. Choose a name,
temperature source and humidity source. Each entry shows air VPD, dew point
and absolute humidity using that exact pair. Up to eight named entries are
saved on the controller. Renaming preserves the ID. Deleting and recreating
an entry assigns a new ID. Keep missing inputs assigned or choose compatible
replacements using **Bearbeiten**.

Select **Luft-VPD [kPa]**, **Taupunkt [C]** or **Absolute Luftfeuchtigkeit
[g/m³]** from a named entry in a PWM fan rule. Enter the target in the selected
unit. A missing or stale input uses the configured fan fallback. Its stable
source key keeps the rule and history attached through a rename. The firmware
blocks input changes and deletion while a saved fan rule references the
entry. To change its inputs or remove it, first update the rule's source.
## Dew point margin

In a named sensor's editor, enable **Taupunktabstand berechnen**. Choose a
physical temperature measurement at the surface of interest and the dew point
from another named sensor that represents the surrounding air. The margin
is the measured temperature minus that dew point, in kelvins (K). For example,
`12 °C − 9 °C = 3 K`. A result at or below zero means the surface is at or below
the calculated dew point. Interpretation depends on sensor placement and
measurement accuracy.

GROVA evaluates named dependencies before their consumers. A chain may contain
up to three named entries. Self-references, indirect cycles, missing named
sources and unsupported input quantities are rejected during save or restore.
From .544 the editor disables dew point choices that would create a cycle
or a fourth level anywhere in the chain. The browser also checks the IDs
and dew point edges in a backup before allowing a restore request. Check
the file on the Core for the remaining input, compatibility and storage
checks. Two entries can compare their physical readings with each other.
Such comparisons consume no derived value and add no calculation level.
The editor and firmware protect references from deletion and climate-input
changes. The margin is available in **Sensoren** and **Messwertverlauf**.

Both input samples must be valid and less than ten seconds old. Their sample
times can differ by at most two seconds. The older input determines the
reported age. Missing, stale or incompatible inputs produce null values.

## Leaf VPD

In the named sensor editor, choose **Blatttemperatur gemessen** and assign a
temperature sensor placed to measure the leaf. For **Blatttemperatur geschätzt**,
enter the difference between leaf and air temperature in K. For example,
`−2 K` represents a leaf estimated to be two degrees cooler than the air.
The estimate is labelled in the sensor list and has a separate history series.

Leaf VPD is `e_s(T_leaf) − e_air` in kPa, using the same Magnus formula as for
air VPD. The result can be negative if the leaf temperature is below the air
dew point. Measured mode uses the selected leaf sensor and does not fall back
to an estimate if that sensor becomes unavailable. Measured inputs follow the
same freshness and maximum sample separation as the other climate readings.
The model assumes saturated vapor pressure at the leaf temperature.
Both modes require a leaf temperature from −40 to 60 °C. Estimated mode
accepts an offset from −100 to +100 K and applies the temperature range to
the sum of air temperature and offset. At 20 °C and 50% RH, a measured
leaf temperature of 18 °C or an estimated offset of −2 K gives 0.89301 kPa.
[Greenhouse leaf-to-air vapor pressure study](https://doi.org/10.3390/agronomy10121985)

PWM fan rules can select either measured or estimated leaf VPD by its
distinct signal ID. The target and limits use kPa, and negative targets
are supported. Missing, stale or invalid data uses the configured fan
fallback. Remove the rule binding before changing the leaf temperature
source, estimation offset or mode, including through backup restore.

## PWM fan rules

For FAN 1 or FAN 2, choose **Sensorgesteuert**, add a measurement and select
**Luft-VPD [kPa]** for the intended sensor. Enter a target in kPa and choose
the response direction and missing-input output. Save and use the usual
review and resume flow before enabling operation.

The rule can bind to a named virtual sensor or to air VPD from a single
compatible physical sensor. Both choices are independent of the overview's
source selection. A different sensor cannot silently take over.
Once the sample is stale, the existing rule fallback applies and the event
log reports the VPD input loss. Pause and the existing fan driver protections
continue to apply.

## OLED

Open **Climate** to see **Air VPD** in kPa. It follows the overview's selected
input pair. A missing, stale or misaligned pair is shown as `-- kPa`.

## History

In **Messwertverlauf**, select air VPD for a physical sensor or air VPD,
dew point, absolute humidity, leaf VPD or the configured dew point margin
for a named virtual sensor. The controller
records these qualified readings every 30 seconds in the existing volatile
buffer. Invalid and stale readings appear as gaps. An entry's name may
change without creating a second series. Derived series share the existing
limit of 64 series with physical readings and output metrics.

Remove VPD rules from the equipment configuration before downgrading to
firmware that does not recognize `climate.air_vpd_kpa`. Keep an equipment
backup from before introducing these rules for use with older firmware.

A configured dew point margin can drive a PWM fan rule with targets and
limits from −100 to 100 K. Changes to its surface or dew point reference
require removing the rule binding first. Backup restore also preserves the
physical temperature and humidity inputs of the referenced dew point.

## Named vapor pressures

Each named air sensor exposes `climate.saturation_vapor_pressure_kpa` and
`climate.vapor_pressure_kpa` in kPa. They are calculated with the same
temperature and humidity inputs as the named air VPD and share its freshness
checks. Status, history, and MQTT carry these identifiers. Vapor pressure is
the water vapor partial pressure and differs from ambient barometric pressure.
Both can drive a PWM fan rule using the named source. Targets and alarm
limits accept 0–21 kPa. A stale input uses the configured sensor fallback.

## Estimated wet-bulb temperature

The named estimated wet-bulb value can drive a PWM fan rule with targets
and limits from −40 to 60 °C. The source is labeled as estimated in the
wizard, and stale or invalid inputs use the rule's configured fallback.

The overview and named virtual sensors show **Feuchtkugeltemperatur
(geschätzt)** in °C using the selected air temperature and relative humidity
pair. Named sensors also record it in the RAM history. The estimate uses
Stull's equation at standard sea-level pressure. GROVA limits the fit to
air temperatures from 0 to 50 °C and humidity from 5 to 99% to avoid the
cold, dry corner. Above 99% RH, it interpolates to the exact saturated value
(wet bulb equals air temperature at 100% RH). The estimate is capped at the
air temperature. Values outside the supported input range are unavailable.
[Stull (2011), Eq. 1](https://doi.org/10.1175/JAMC-D-11-0143.1)

At 20 °C and 50% RH the estimate is 13.70 °C. The controller uses standard
pressure for this estimate even when a pressure sensor is present.

## Compare two locations

Create a named virtual climate sensor for each location with its own physical
temperature and humidity sources. Edit the location you want to evaluate and
select the second sensor under **Mit welchem Klimasensor vergleichen?**.
GROVA subtracts the reference temperature and relative humidity from the
edited sensor's values. A result of −10 K and −25 percentage points means the
edited location is 10 °C colder and has 25 percentage points less relative
humidity. For example, 20 °C and 50% RH compared with 30 °C and 75% RH gives
those results.

Each difference requires two valid readings of its own quantity within two
seconds of each other and fewer than ten seconds old. A missing humidity
reading can leave the temperature comparison available. History uses K and
percentage points. An active reference can be renamed. Remove its comparison
bindings before changing its physical inputs or deleting it. The comparison
reads the reference's physical measurements even if it also defines a
comparison of its own. Relative humidity difference alone does not establish
which air contains less water or the drying potential of ventilation.

Both differences can drive PWM fan rules. Temperature differences use
kelvin and relative humidity differences use percentage points. Targets can
be negative. If either location is unavailable, the rule uses its configured
fallback. Remove dependent rules before changing the comparison reference
or its assigned sources, including through backup restore.

## Compare an SCD4x reading with a reference meter

From Sensors, select the SCD4x serial and the channel to compare. Founder
.367 exposes cached CO₂ (ppm), temperature (°C) and relative humidity (%)
from the same device. Each channel has its own browser correction. Enter the simultaneous meter reading. Founder .315 checks the
controller, boot, source, serial and sample age before showing the proposed
difference. Saving it in the browser enables a corrected preview on the same
board, connector and serial. The ppm input is bounded by the unsigned 16-bit
representation of the raw signal. It does not specify meter or sensor accuracy.
Calibration commands, automation inputs and the raw sensor readings are
unaffected by this browser preview.

## Compare CO₂ readings

Open a named virtual climate sensor and enable **CO₂ vergleichen**. Select
one physical CO₂ sensor for the location and another for the reference.
These choices are independent of the temperature and humidity inputs. GROVA
subtracts reference from location and displays the result in ppm, for example
535 ppm − 720 ppm = −185 ppm. The comparison also appears in the RAM history.

The two readings must come from distinct sensors, be valid, be fewer than ten
seconds old and be within two seconds of each other. An absent or delayed
reading leaves a gap. The stored reference remains selected while disconnected
and resumes when the same physical source returns. A change of inputs within
the same named sensor keeps its earlier RAM history.

For a PWM fan rule, choose **CO₂-Differenz** from the named sensor and set
the target in ppm. Negative targets are supported. An unavailable comparison
uses the configured fallback. Remove the rule before swapping, replacing
or clearing the assigned CO₂ inputs, including during backup restore.

## Estimate ventilation drying potential

The editor disables inputs used by saved fan rules. Removing the rule unlocks its inputs.

Either pressure mode can drive a PWM or 0–10 V fan rule. Choose the corresponding
**Trocknungspotenzial** entry and set a signed target in g/kg. The
standard-pressure entry is marked **geschätzt**. The fan uses its configured
fallback if any required measurement is unavailable. Remove the rule before
changing its comparison reference, pressure mode or pressure inputs.

Edit the named sensor for indoor air and select the outdoor climate sensor in
**Mit welchem Klimasensor vergleichen?**. Enable **Trocknungspotenzial beim
Lüften** with one of these pressure modes:

- **Standarddruck (Schätzung)** explicitly assumes 1013.25 hPa at both
  locations. The displayed value and history identify this estimate.
- **Gemessener Luftdruck** uses the selected local and reference station
  pressure readings. A shared sensor can be selected when both locations
  reasonably share the same pressure. This mode requires all selected
  readings, including pressure. It retains the measured-pressure mode during
  missing data and shows a gap until measurements return.

GROVA computes the water vapor mixing ratio at each location using
`w = 621.97 × e / (P − e)`. Vapor pressure `e` is RH multiplied by
the Magnus saturation pressure, with RH expressed as a fraction and both
`e` and station pressure `P` in hPa. The output is `w_indoor − w_outdoor`
in grams of water per kilogram of dry air. Positive means the outdoor air
contains less water per kilogram of dry air. For example, indoor 20 °C at
55% RH and outdoor 10 °C at 80% RH yield approximately +1.90 g/kg under
standard pressure. Small differences can be within sensor uncertainty.
The calculation requires finite, positive station pressure strictly above
the water vapor partial pressure at each location. At 0 °C and 100% RH the
vapor pressure is 6.1094 hPa. At or below that pressure the mixing ratio is
unavailable. At 20 °C and 50% RH, the mixing ratio is 7.24518 g/kg at
1013.25 hPa and 8.16884 g/kg at 900 hPa.
This comparison describes the moisture content of incoming air. Actual
drying speed also depends on airflow, moisture sources and condensation.
[National Weather Service mixing ratio](https://www.weather.gov/media/epz/wxcalc/mixingRatio.pdf)

All inputs must be valid and fewer than ten seconds old, with a maximum
two-second spread between the oldest and newest required samples. The
measured-pressure and standard-pressure results have separate history
series. This feature displays a measurement-derived estimate and does not
operate ventilation equipment.

## Equations

Let `T` be air temperature in °C and `r = RH / 100` the relative humidity
fraction. The Magnus approximation over liquid water is used over
`−40 ≤ T ≤ 60` and `0 ≤ RH ≤ 100`.

| Reading | Equation | Unit |
| --- | --- | --- |
| Saturation vapor pressure | `e_s = 0.61094 × exp(17.625 × T / (243.04 + T))` | kPa |
| Water vapor partial pressure | `e = r × e_s` | kPa |
| Air VPD | `e_s − e` | kPa |
| Dew point | `243.04 × γ / (17.625 − γ)`, with `γ = ln(r) + 17.625 × T / (243.04 + T)` | °C |
| Absolute humidity | `1e6 × e / (461.52 × (273.15 + T))` | g/m³ |

Dew point is unavailable at zero RH or when the result falls below the
documented range. The subzero calculation still uses liquid-water saturation.
Absolute humidity is the mass of water vapor per volume, calculated with the
ideal gas relation and the specific gas constant for water vapor. At 20 °C
and 50% RH the calculated air VPD is 1.16672 kPa, the dew point is 9.26111 °C
and the absolute humidity is 8.62355 g/m³.

References [Alduchov and Eskridge, Improved Magnus Form Approximation of Saturation Vapor Pressure](https://digital.library.unt.edu/ark:/67531/metadc693874/)
and [NIST JANAF Thermochemical Tables, water](https://janaf.nist.gov/pdf/JANAF-FourthEd-1998-Hydrogen.pdf).

## Assigning a source policy to a running rule

From Founder .345, an equipment or fan automation rule may include a
`source_policy` object. Use the same four fields as the preview below.
The rule's `source` must equal the first policy source and its `signal`
must match the policy quantity. Configure the rule through the normal equipment
save path. In the browser, first preview the policy for this Core. Open the
rule editor, choose its primary measurement and explicitly select the policy
under **Quellenrichtlinie**. Saving the equipment persists the assignment.
Founder .347 writes equipment schema 8 whenever a rule has a policy. Earlier
firmware with a schema-7 ceiling rejects this equipment configuration. The
.345/.346 images wrote policies under older schema numbers; use the updated
backup tools and review the configuration before downgrading. A previously
released policy configuration can require a new local release after migration
because its portable fingerprint includes the schema.

Selecting the primary-only option removes it. Existing rules default to their
single exact source. When that source goes stale, the rule uses its configured fallback and the selected history series records a gap. The next valid sample carries its own measurement time.

On each evaluation the first fresh, time-qualified source supplies the rule
input if quorum, skew and spread pass. A blocked selection enters the rule's
existing missing-input handling. Status retains the configured primary in
`source` and exposes `selected_source`, `selection_reason` and
`primary_quality` for assigned rules. The volatile `SOURCE_CHANGED` event
records selection changes, including loss and recovery. Source identity in
the runtime policy is the exact source ID. Browser serial checks apply when
reviewing saved previews. Physical disconnect, replacement and recovery
remain pending.

## Physical source redundancy preview

Founder .301 evaluates one physical quantity across two to eight explicitly
ordered source IDs. In the sensor view the first input is the primary and
the second is its fallback. The HTTP preview additionally supports longer
lists. Example request for `POST /api/v1/sensors/redundancy/preview`:

```json
{"signal":"climate.temperature_c","sources":["SHT4x@ch0/0x44","SHT4x@ch1/0x44"],"quorum":1,"max_spread":2}
```

The requested quorum must be reachable with sources capable of a precise
measurement time. MQTT v1 supplies an age bound, so its sources cannot
contribute to this count. Direct MQTT rules remain available. Local
sensors count as capable even while disconnected. New assignments, draft
previews and backup restores check targets, limits and curve inputs against
every configured source range. Existing saved rules remain readable.

The controller reads cached samples at one uptime. Missing, stale and invalid
values do not count toward quorum. All valid samples must fit the existing
2,000 ms alignment window and the supplied spread in the quantity's unit.
If they do, the first valid source supplies the reported value. The response
includes each source's quality, the valid count, and the selected source or
the reason selection failed. Re-evaluating the policy can return a recovered
primary. This read-only preview operates independently of stored automations.

In .303 you can save the last successfully checked two-source policy in the
browser for the current Core. Reopening the same board restores the selection.
The sensor panel lists up to twelve changes observed by manual checks in this
page session. Editing the policy or changing controller/boot clears the list.
A failed check breaks continuity. Saving or deleting the selection writes only
to the browser. An observed change is dated at the time of the check.

With two fresh sources, the browser shows the difference between their sample
ages and the controller's reported timing limit. A response must echo the
requested source order and quorum. Inconsistent times or sources withhold
the preview and prevent saving it. The .316 controller includes
`max_sample_skew_ms` in the read-only reply.

### Recording physical failover

Founder .302 also returns the controller ID in each preview. On a separate
bench fixture, record the initial working primary, disconnect the primary,
allow its sample to expire, and reconnect it. Replace the example origin,
board ID, ordered source IDs and acceptable spread with those of the fixture.

```sh
python tools/record_redundancy.py record http://cube.local --board-id grova-core-001122AABBCC --signal climate.temperature_c --source SHT4x@ch0/0x44 --source SHT4x@ch1/0x44 --quorum 1 --max-spread 2 --interval 5 --samples 36 --output failover.jsonl
python tools/record_redundancy.py report failover.jsonl --require-recovery
```

Each policy check goes to the read-only preview route. The new local file stores
the policy, request times and observed values and qualities. Identity is by
board and physical address/lane. A replaced unit at the same address requires
a separate serial check. A request error records an unavailable observation.
A returned policy decision with too few valid sources records a quorum loss.
Replay starts a new baseline after an unavailable observation, a boot
change, or a sampling gap exceeding twice the requested interval.
`--require-recovery` requires the full requested sample count and at least
one contiguous primary/fallback/primary cycle. Additional errors and quorum
losses remain visible in the report.

To observe a running rule on the commissioned fixture, use the same ordered
policy arguments and add the rule slot, one-based priority and the equipment
revision from the installed configuration. For example, add
`--rule-slot FAN1 --rule-priority 1 --equipment-revision 7` to the record
command above with a new output filename. Slots are `dev1` through `dev5`
and `FAN1` or `FAN2`. This mode reads local status and stores only the
assigned policy, identity and rule decision. A paused unit, blocked execution,
changed assignment or old evaluation records an unavailable observation.
An evaluation must be younger than both ten seconds and twice the requested
poll interval. The same report command counts contiguous recoveries and shows
the primary quality at each transition. An observed source change documents
the software decision. Record the physical sensor action and output separately.

For evidence that this particular rule also determined demand, use
`report CAPTURE --require-selected-recovery`. The capture must be complete.
At the last primary, every observed fallback and the recovered primary, rule
arbitration must select the pinned priority. The trace retains the rule request
and resulting equipment demand in percent. A competing rule can win while the
pinned rule still observes fallback. Older captures without arbitration evidence
remain readable and can establish source recovery only.

For running rules, each accepted cycle includes the last primary and first
fallback evaluation ticks, followed by the last fallback and recovered primary
ticks. Both pairs are in milliseconds on the same controller boot. Their
difference uses unsigned 32-bit arithmetic across uptime wrap. A backwards or
ambiguous tick, or a changed selection at the same millisecond, breaks the
cycle. Host request times describe when the cached decision was read.

Each recovery lists the elapsed request-start times for the last primary
observation, the first and last fallback observations and the recovered
primary. With one fallback observation its two timestamps coincide. These
times locate the observations in the capture. Physical disconnection,
reconnection and controller switching latency require separate measurements.

New captures also record when the preview attempt finished on the host,
including response processing. A switch to a reserve was observed between
the last primary request start and the first fallback request completion.
The return to primary is bounded by the last fallback request start and the
recovery request completion. Replay omits completion times for older captures
and rejects overlapping requests in the sequential recorder trace.
If request starts meet the cadence but the span from the preceding start to
the current completion exceeds twice the interval, replay emits
`observation_timing_uncertain`. The response still counts toward its
observed state and starts a new baseline. A recovery cannot bridge that
uncertain interval. Start-only captures retain their original cadence check.

For each fallback decision, `fallback_skips_by_source` counts why the
higher-priority sources were skipped. It uses their recorded quality or
`unknown_sample_time` when the controller could only bound the age. An age
upper bound alone cannot establish a fresh measurement. Requests without
a usable preview contribute no source-level diagnosis.

When the preferred source remains unavailable and the selected reserve
changes, the event list records the old and new source IDs even though both
decisions have state `fallback`. Returning to the first configured source
completes the recovery cycle.

Replay compares the selected value with the observation for the first eligible
source and checks the reported spread against the fresh source values, allowing
for their JSON rounding. A single fresh source must have zero spread. A blocked
decision carrying a selected value or a response declaring a different skew
limit cannot count as recovery evidence.

For SHT4x or SCD41 fixtures, add `--record-serials` to the record command.
The recorder reads the descriptor endpoint before the first preview and after
the final preview. It retains only the selected sources' serials and per-boot
replacement counts. To qualify both the observed policy cycle and the sensor
identities, pass `--require-recovery --require-stable-serials` to the report.
Both selected units must be identifiable at the endpoints. They may disconnect
during the intervening previews. A changed serial, an increased or saturated
replacement count, an ambiguous duplicate serial, a missing endpoint, or a boot
change prevents identity acceptance. This matches the controller's observed
inventory and replacement counters. It cannot detect a replacement that the
sensor driver never observed.

When a checked policy is explicitly saved in the Founder browser, it records
available descriptor serials for the two selected sources. Opening the panel
again compares them with the inventory for the current board and boot. A changed
serial shows the source and both serial numbers. An absent pinned source is
reported as unverifiable. Older selections still load with their original
settings. Checking the inventory leaves the saved selection and outputs alone.
