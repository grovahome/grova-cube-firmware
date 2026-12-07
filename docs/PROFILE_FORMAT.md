# Portable application profiles

Schema version 1 has a host validator and tested examples. Founder supports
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

Schema 1 covers simple automatic rules. Advanced expressions, phase
transitions, virtual-sensor definitions and dashboard presets remain
future extensions.

The importer supports schema 1. It rejects unknown older and newer
schema versions before preparing a draft. A future schema revision
needs an explicit version-specific migration and tests against
schema 1 before import compatibility changes.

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
and let users try role mappings. These selections remain in the browser.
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
