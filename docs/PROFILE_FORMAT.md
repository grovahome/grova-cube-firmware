# Portable application profiles

Status: design draft for the ESP32-S3. Portable profile import and activation
are backlog items tracked in the [master roadmap](MASTER_ROADMAP.md).

## Existing exchange format

The current [equipment backup](history-backup.md#equipment-backup) is
`grova-core-equipment` version 1 and contains the hardware profile and a
revisioned schema-1 equipment configuration. It preserves actual assignments on
compatible boards. The backup omits network credentials and run journals and
restores with operation paused.

## Proposed portable format

Use a distinct, versioned JSON format discriminator and schema version. Keep
profile identity/version, minimum firmware, descriptive metadata and license
separate from schema compatibility. Declare required and optional
capabilities, sensor roles, actuator roles, derived signal declarations and
automation. A later schema may also describe phase transitions, target
ranges, presentation defaults and insights. Store documented assumptions and
safety constraints with the profile.

Profiles use semantic roles such as `air_temperature` and `exhaust_fan`.
The local controller owns mappings to existing sensor instances and assigned
equipment. A profile carries neither pin numbers nor deployment-specific
credentials, network identities or physical output assignments. Derived
signals and conditions use a bounded set of typed operations.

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

Publish a shared schema and fixtures after the identity and rule model are
settled. Firmware, UI and CI must validate the same semantics before a
community catalog is introduced.
