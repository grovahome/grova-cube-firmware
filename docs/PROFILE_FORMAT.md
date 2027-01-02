# Portable application profiles

The host validator supports schema versions 1 and 2. The four bundled examples use version 1. Founder supports
role preview and paused import for the simple automation format.

## Existing exchange format

The current [equipment backup](history-backup.md#equipment-backup) is
`grova-core-equipment` version 1 and contains the hardware profile and a
revisioned equipment configuration. It preserves actual assignments on
compatible boards. The backup omits network credentials and run journals and
restores with operation paused.

## Portable profile schema 1

Save profile files as UTF-8 without a byte order mark (BOM). Settings reports
invalid encoding before requesting role candidates.

The format discriminator is `grova-application-profile`. The [JSON
schema](../profiles/schema.json) specifies identity, version and license,
description, sensor and device roles, simple automatic rules and safety
notes. `minimum_firmware_version` is an optional compatibility declaration
for profiles targeting an exact importer version. The examples use
the schema version and omit that optional version pin.

Profiles use semantic roles such as `air_temperature` and `exhaust_fan`.
Sensor roles specify a GROVA signal quantity and device roles specify
a switch, variable output or timed-pulse capability. Both kinds specify
whether a mapping is required. Rules refer to these roles. The local
controller owns deployment-specific bindings. Pin numbers, physical
assignments, network identities and credentials have no fields in this format.

Founder .547 accepts all 14 named climate quantities in sensor roles for
both schema versions. Use the exact signal ID listed in the
[schema](../profiles/schema.json). For example, a role for a dew point
margin in kelvin can use the following declaration.

```json
{"margin":{"label":"Dew point margin","quantity":"climate.dew_point_margin_k","required":true}}
```

Place the declaration inside `sensor_roles`. A rule can refer to
`"sensor_role":"margin"`. The operator selects an existing named source
that exposes the requested signal. Creating a profile does not create
the virtual sensor. The measured and estimated variants of leaf VPD and
drying potential each have distinct IDs. Use the ID for the intended
temperature or pressure mode. Earlier importers can reject the new IDs.

## Portable profile schema 2

Schema 2 requires at least one of `overview`, `phases` and `zones`. To convert
a schema 1 profile, keep its roles, rules and metadata, set `schema_version`
to `2`, and add the desired section. An overview preset specifies one or more
boolean visibility choices, for example:

```json
"overview": {"widget.climate": true, "widget.schedule": false}
```

This example shows **Berechnetes Raumklima** and hides **Nächste Aktion**.
`widget.resources` controls the internal heap and PSRAM readings in **Speicherreserven**.
`widget.metrics` shows the live readings and `widget.trends` enables the
miniature graphs inside those readings. Hiding the readings preserves the
graph preference. `widget.alerts` shows the newest logged warning. The
operation state and active warning banner always remain independent.
`widget.profiles` and `widget.zones` show the draft while its Core,
boot and equipment revision match. The zone widget also lists separately
the saved assignments from connected status. Only those rows carry
runtime rule demand or a paused or blocked indication.
Any omitted widget keeps its current setting. Both Founder preview routes
validate the preset. In System, review the proposed visibility changes and
choose **Profilansicht in diesem Browser übernehmen** to save them for this
controller in this browser. Choosing a file alone only previews the preset.
The existing layout dialog supports manual edits and explicit sharing.
Equipment import and release have their own controls.

A schema 1 file retains its original behavior. Importers limited to schema 1
reject schema 2. Other version numbers, unknown widget IDs, empty presets and
non-boolean choices fail validation.

A zone plan assigns each declared device role to exactly one of up to seven
zones. A zone ID follows the profile ID grammar. Each zone declares its
device roles and the sensor roles its rules may read. Multiple zones may
explicitly include the same sensor. The import preview rejects two device
roles bound to the same physical slot. The binding and change previews name
the zone of each device. Applying a reviewed draft on .468 or later
stores the zone ID alongside each imported automatic assignment in
equipment schema 9, or schema 10 when another local role already uses
[block actions](api.md#block-actions). Sensor roles resolve to concrete rule sources
during preview. The portable role lists stay in the source file.
Later local edits can change those bindings independently. Check the
actual rules before release. A shared sensor is allowed. A shared
actuator or power companion is rejected before saving.

```json
"zones": {
  "north": {"devices": ["north_fan"], "sensors": ["north_temperature"]},
  "south": {"devices": ["south_fan"], "sensors": ["south_temperature"]}
}
```

A phase plan lists one to sixteen distinct IDs in order. Each ID follows
the profile ID grammar. The minimum active time per phase is an integer from
0 to 31,622,400 seconds. For example:

```json
"phases": [
  {"id": "observation", "minimum_active_s": 3600},
  {"id": "review", "minimum_active_s": 0}
]
```

System previews the ordered plan. To start a private journal from that
revision, run `python tools/cycle_journal.py start cycle.sqlite --title
"Trial" --epoch 1796688000 --phase-profile profile.json` on one line. The
host validates the complete portable profile and pins its ID, version and
exact file digest. The journal owns its manual cursor.

On Founder .463, **Nur Phasenplan auf dem Core speichern** copies the
profile ID, version and ordered minimum durations into a separate local
clock. It works even when equipment roles are unbound. The operator
reviews the names and times, confirms saved Pause and releases operation
separately. The clock measures released time, including time when
individual outputs happen to be off. It excludes Pause and power loss.
Changes to the wall clock do not advance it.

In **Phasenzeit auf dem Core**, choose **Stand speichern** in Pause before
a planned restart. Only the last saved elapsed time survives interruption.
After a restart the operator must arm timing again in Pause. **Nächste
Phase** requires the active minimum and starts the next counter at zero.
Reaching a minimum never switches a load or changes a rule. Removing
the local plan leaves the host journal and installed equipment intact.
The two cursors do not synchronize. Portable automatic phase actions
and virtual-sensor definitions remain open.

## Example profiles

Open **Anwendungsprofil prüfen** in Founder Settings and select a
profile JSON file. Review bindings against the installed sensors and
equipment. For the automation examples, review targets, delays and
sensor fallback during the paused import before releasing operation.

| Example | Binding and limits |
| --- | --- |
| [Temperature ventilation](../profiles/examples/temperature-ventilation.json) | Bind an exact air temperature reading and a variable exhaust fan. Verify the fan's actual cooling effect and tune the example target. |
| [Humidity exhaust](../profiles/examples/humidity-exhaust.json) | Bind enclosure humidity and a variable exhaust fan. Verify that incoming air dries the enclosure before using this rule. |
| [Storage sensor checklist](../profiles/examples/storage-monitoring.json) | Use the preview to verify the storage temperature and humidity sources, then select those sources on the dashboard. |
| [Two-location enclosure observation](../profiles/examples/enclosure-observation.json) | Use the preview to identify two distinct temperature sources. Humidity is optional. Live-animal applications require qualified limits and independent safeguards. |

The observation examples leave device roles and automation empty.
Their preview selections stay in the browser, and dashboard cards
are configured separately. Every example passes the schema validator
and Founder binding preview fixture in CI.

## Profile catalog

Review two local revisions with
`python tools/validate_profiles.py --compare previous.json candidate.json`.
Both files must pass the portable contract and share a profile ID.
The JSON report lists changed field names and added, removed or
changed roles and automation entries. It includes the two revision
labels and leaves the file contents in the source files.

Use a local profile archive to retain and recover revisions.

```sh
python tools/profile_library.py archive previous.json --library my-profile-archive
python tools/profile_library.py restore temperature-ventilation 0.1.0 restored.json --library my-profile-archive
python tools/profile_library.py clone previous.json my-ventilation.json --id my-ventilation --version 1.0.0
```

Archive and restore preserve the validated package bytes. Clone changes
the ID and version while retaining the portable roles, rules and license.
Each command creates a new file with no overwrite. Use a local
filesystem that supports hard links for atomic file creation. Select a
recovered file in the existing paused import workflow to review its
controller bindings.

Founder `.219` includes the curated examples under **System → Anwendungsprofil
→ Profilbibliothek auf dem Core**. Open the library, load its list and
select an example to start the existing role review. The library is
served by the controller and works without an Internet connection.
The file picker continues to accept other compatible profiles.

The repository's [catalog](../profiles/catalog.json) indexes the curated
examples and reviewed library submissions. Catalog schema 1 lists the
profile ID, profile version, name, category, author, license, path and
lowercase SHA-256 of the exact UTF-8 file bytes. Use the index and profile
from the same Git commit or tag. Select a specific profile version when
using the catalog with the existing local import workflow.

Submit a library profile as a pull request with a file named
`profiles/library/<id>-<version>.json` and its entry in the catalog.
Use a stable category and include the license and installation-specific
safety notes. Reviewers check the license, required bindings, measured
inputs, fallback behavior and applicability of the safety notes before
accepting a submission. Publish changes to a reviewed library profile
under a new version.

`python tools/validate_profiles.py --catalog` checks that the catalog
lists every profile in the managed folders exactly once, verifies the
digest and metadata, and runs the portable schema and semantic
validation on each package. The validation also runs in CI.

### Optional community download page

After the author has agreed to distribution and the package has passed the
catalog review above, select the exact revisions for the download page.
From the repository root, pass each approved catalog SHA-256 separately:

```sh
python tools/profile_hub.py profile-library.html --approve 18a6a636f1e94e72bd8191efb542387890a62fd1bbc14f46ce3d899b9bfc5f95
```

The tool uses the same Python dependencies as the catalog validator. Choose
a new output filename in an existing directory on a filesystem supporting
hard links. The command checks the catalog, embeds the selected original
JSON bytes and writes one HTML file. Each updated revision needs its own
approved digest. Keep the author's consent with the submission review.

Open the page directly in a browser or serve the file from a static host.
Search by name, ID or version. Enter a target firmware string to show
exact matches and profiles without a firmware restriction. Review the
safety notes and digest, download the revision, then use the existing
local file import and binding preview. Search and downloads work offline.

## Validation and activation contract

- Validate type, size, schema, compatibility, units, numeric ranges and graph
  complexity before preparing any change. Reject cycles and executable content.
- Resolve required roles explicitly. Unsupported or missing optional roles
  must be visible. Required roles block activation of the affected functions.
- Preview affected settings and preserve a separate local backup. Apply the
  validated candidate as one paused configuration update. Activation requires
  explicit confirmation and the normal device interlocks.
- Migrate older schema revisions deliberately. Preserve existing v1 equipment
  backup semantics and exclude credentials from portable exports.

## Controller preview and paused import

The [binding preview API](api.md#profile-role-candidates) identifies
recognized sources and assigned devices that fit each declared role. It
allows **Anwendungsprofil prüfen** in Settings to show available choices
and let users try role mappings. Configured MQTT inputs are eligible for a
role with the same quantity. An operator can review the current quality
and select the exact local source. These selections remain in the browser.
Both controller previews require one to eight nonempty safety notes with
at most 400 Unicode code points each, encoded as valid UTF-8.
Both also require a lowercase profile ID of up to 48 characters and a
profile version of up to 40 characters with three numeric components
and an optional suffix as defined in schema 1.
The name, description, category, author and license are required UTF-8
strings with the length limits from the schema. If supplied,
`minimum_firmware_version` must be a nonempty UTF-8 string of at most 64
Unicode code points. Both controller previews require an exact firmware
version match when the field is present. An incompatible profile is rejected
before the controller builds role candidates.
Both previews reject unknown top-level fields and require an automation
object with up to seven entries. Role labels contain 1 to 80 Unicode
code points. Role identifiers, quantities and capabilities match the
schema values in full.
Both previews also validate portable rule structure, declared role
references, value ranges and pulse settings before returning candidates.
The binding preview accepts up to 12 KiB and five JSON object or array
levels. The import request allows up to 14 KiB and one additional wrapper
level for the four documented request fields.
Each preview accepts a single JSON object followed by optional JSON whitespace.
Object keys and string values must use double quotes. Control characters
U+0000–U+001F inside strings must be escaped. Numbers follow JSON syntax,
including the digit requirements for fractions and exponents.
String escapes follow JSON syntax. A UTF-16 surrogate escape must be part
of a high–low pair.
Duplicate keys are rejected throughout the request, including inside rules and mappings.
The controller returns 503 if the compact candidate list would exceed 12 KiB.
Candidate construction stops once the serialized rows alone exceed that limit.
The final check includes the response fields around those rows.
The nested profile in an import request must also fit the 12 KiB limit
when measured in its compact JSON representation.
The [import preview API](api.md#profile-import-preview) can resolve submitted
bindings to a device configuration and validate that candidate without
applying it. It checks the portable rules and capability-specific fallback
and pulse settings for every automation entry. Valid entries for unassigned
optional device roles are skipped. Bound entries also pass the local device
validator, including the configured maximum runtime for timed outputs.
In Settings, **Änderungen prüfen** shows affected devices,
resolved rules, fallback values and profile notes. **Aktuelle Konfiguration
sichern** downloads the current equipment backup. **Pausiert übernehmen**
rechecks the reviewed draft, downloads an equipment backup for the current
revision and asks the controller to save while paused. Review the device
assignments before explicitly choosing **Betrieb fortsetzen**. If the draft
has changed or the backup cannot be fetched, no save is attempted.
Replacing or clearing the file while the backup request is pending cancels
that import. A replacement file requires a new review before it can be applied.
If the controller saves Pause and the subsequent configuration write
fails, the original configuration is retained and operation stays paused.
After a confirmed save rejection, Settings requests fresh controller status
and displays the rejection. Another attempt requires a new review.
If the save reply is lost, Settings clears the reviewed draft and waits
for fresh status. It reports whether the same controller returned a changed
or unchanged equipment revision. A changed revision prompts the user to
verify the saved rules before resuming operation. The operation banner
shows the Pause state reported by the controller. The browser sends no
repeat command. A new attempt starts by selecting the file and reviewing
the draft again.
The downloaded equipment backup is available for a paused restore.

## Host validation

```sh
python -m pip install jsonschema==4.25.1
python tools/validate_profiles.py
python tools/validate_profiles.py path/to/profile.json
python tools/validate_profiles.py --firmware-version TARGET_VERSION path/to/profile.json
python tests/controller/profile_format_test.py
```

The validator checks JSON Schema and role references, the fallback and pulse
rules for each device capability, and the 12 KiB file limit. It rejects
duplicate JSON keys, non-finite numbers and unpaired Unicode surrogates.
For rejected files the validator identifies the input by argument position.
Schema errors report the failed rule. The validator and library commands
keep profile values and private role names out of validation diagnostics.
With `--firmware-version`, it checks the optional firmware requirement
using the same exact-version rule as Founder. Without that option it
validates the portable file independently of its deployment target.
CI passes the same conformance cases to the validator and both Founder
preview routes. The browser validates file encoding and sends the profile
to those routes for format and rule checks. Local binding validation and
the ordinary release interlocks govern activation.
