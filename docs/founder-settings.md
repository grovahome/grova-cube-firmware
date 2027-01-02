# Founder settings and recovery

This inventory covers the `grova_founder_s3` application, starting with .449.
The [build filter](../platformio.ini) selects the controller and the
shared fan, Rest and Wi-Fi services. Each store has its own version.
A firmware version alone cannot identify which legacy records are still
present on a particular Core. Use the API for changes. Keep raw flash,
credentials and pump journals off portable configuration exports.

## Release and recovery

The fields of `settings_checks` cover the application, equipment,
Pause, clock, fan, Wi-Fi storage and, from .588, saved I²C profiles.
The [application](../src/controller/app.cpp) initializes the outputs off. An automatic start requires an open Rest
byte and a valid Run. Current Run records bind the equipment revision,
portable configuration fingerprint, timezone and virtual registry. From
.587 this also includes the checksum of a saved I²C profile table. A
clock that has yet to synchronize, provisioning and an active service
test can delay a start. A failed mandatory store revokes a pending
release. Inspect [local diagnostics](api.md#equipment-storage-diagnostics)
before changing data.

1. Keep loads isolated if the persisted state is uncertain. Check the
   board identity, boot session and equipment revision. Save the diagnostic
   report. Recheck them after any restart.
2. Request Pause or Stop and verify the reply and fresh status.
   Check `rest_mode.enabled`, zero reported output duty,
   `schedule_run_enabled` and `schedule_resume_pending` both false, and
   `pause_save_failed` false. A temporary runtime interlock alone does
   not prove a durable Pause.
3. Review failed stores below. Preserve journals and unsupported records.
   Use the scope-specific preview and the current revision before any
   restore. Resolve dependencies such as named inputs before rules.
4. Verify the persisted mappings, daily reservations, clock, devices
   and source selection against the reviewed configuration. A successful
   repair leaves Pause in place. Release separately after checking the
   actual installation and the next scheduled actions.

When one release record is unreadable the other can close. If neither
can be read, `resume-block` provides a further opportunity to persist
the stop. From .572 this fallback covers an ordinary Pause, global stop,
fan policy repair and a rejected release if neither record confirms
Pause. It also covers the OTA interlock introduced in .440. The block
clears only after both Pause records verify. Check the fan settings
and the Pause warning before issuing a new release. Recovery cannot be
guaranteed against loss of all corresponding records, restoration of
an older coherent flash image or a completely unwritable partition.
Firmware through .437 cannot enforce the new recovery block. Verify
both Pause records before changing to such a build. See the
[storage fault procedure](api.md#schedule-recovery-after-a-storage-fault).

## Resetting one scope

On Founder .448 open **System → Einstellungen zurücksetzen**.
Select one area and review its effects. Choosing an area does
not send a command. Cancel the confirmation to leave all settings
in place. Save any needed backups before confirming.

| Selection | Requirements | Effect |
| --- | --- | --- |
| Geräte, Zeitpläne und Regeln | Confirm Pause, finish drafts and check the current revision | Clears equipment and associated automation, disables both fan ports and preserves pump reservations |
| Benannte Klimasensoren | Confirm Pause and remove equipment or fan references | Clears the named registry while keeping its ID sequence and physical sensors |
| Klimazielwerte | Confirm Pause and check the current pair | Sets the targets to 23 °C and 65% |
| Gespeichertes Core-Layout | Current shared revision | Restores the shared default layout and preserves this browser's layout and current operation |

To clear both bound sensors and their equipment, clear equipment
first, then check the updated sensor list. Confirm each action
separately. After a missing response check the current boot and
the affected scope before deciding whether to retry. A changed boot
clears the selection. A different Core blocks control until reload.

These four actions preserve network credentials, usage journals and
other independent settings. Fault-specific repairs stay with the
fan and pump warnings. Use the [WLAN setup](wifi-setup.md) to
re-provision the network. There is no bulk erase or automatic release
in this workflow. See the [reset commands](api.md) and
[restart matrix](software-validation.md#independent-resets-on-founder-447).

## Stored records

The tables use NVS namespaces and keys. Sizes describe stored payloads,
excluding NVS overhead. Checked records use the implementation's checksum,
a value and its complement, or both. They detect accidental corruption.
These checks confer no access control.

### Application and equipment

| Namespace | Key | Read and upgrade policy | Failure or absence |
| --- | --- | --- | --- |
| `vgrow-rest` | `enabled` | [Rest](../src/modules/rest_mode.cpp) reads one boolean byte. Pause is 1. | Missing on first boot gives no release. An invalid byte blocks release. |
| `founder-app` | `operation` | Pause uses 8 bytes. Run accepts 8, 16, 24, 32 or 40 bytes with paired complements. Subsequent releases use 40. | A missing record with an open Rest gate or a malformed record requires a saved Pause. |
| `founder-app` | `resume-block` | Two 32-bit words. Only zero and its complement are a verified clear. | Absent on a fresh system. Uncertain or active blocks require Pause confirmation. |
| `founder-app` | `targets` | Climate targets read v1 at 12 bytes. Saving writes checked v2 at 16 bytes. | Defaults and optional warning on damaged data. |
| `founder-app` | `climate-inputs` | The fixed source pair reads v1 at 84 bytes. Saving writes checked v2 at 88 bytes. | Default selection and optional warning on damage. |
| `founder-app` | `virtual-sensors` | [Registry](../src/controller/virtual_sensors.cpp) validates sizes for v1–8, names, graph and sources. Named leaf air links use v8. Other saves use v7. | A failed load or unconfirmed write cannot supply a release fingerprint. Restore or reset in Pause. |
| `founder-app` | `dashboard` | [Layout](../src/controller/dashboard_layout.cpp) reads plain legacy JSON or a GDL2 prefix and checksum with up to 8,192 JSON bytes. | Recover the layout independently of operation. |
| `founder-app` | `history-limit` | Four bytes hold version 1, its complement, the maximum tier index 0–3 and its complement. An explicit change in Pause verifies the write. | Missing preserves the original monthly cap. A failed read or uncertain write disables the aggregate tiers until recovery. The short ring and release policy are independent. |
| `founder-app` | `i2c-profiles` | The 220-byte v1 table stores a revision, four profiles with ports and a checksum. | Missing starts empty. Unverified data blocks release. Only a confirmed reset in Pause can clear an unreadable table. Keep separate [profile files](sensor-profiles.md). |
| `founder-app` | `sensor-offsets` | The checked 332-byte v1 table contains a revision and eight source, serial, quantity and offset entries. Empty slots contain zeros. | Missing starts empty. Unverified data disables corrections. A confirmed reset in Pause is available only for an unverified table. Raw readings and control remain independent. |
| `founder-devices` | `configuration` | [Equipment configuration](../src/controller/equipment_config.cpp) accepts schemas 1–10 up to 12,288 bytes. Zone IDs require schema 9 or 10. [Block actions](api.md#block-actions) require schema 10. New saves and baseline updates use a checked first member. | A blank assignment owns no outputs. An invalid assignment blocks release. Restore a reviewed backup in Pause. |
| `founder-devices` | `events`, `events-used` | Manual journal v1 holds 16 event IDs and slots with a checked cursor. An eight-byte marker records first use. | A damaged journal or marker, or a marked missing journal, blocks release. Preserve for inspection. |
| `founder-devices` | `plan-ledger`, `plan-used` | The [plan journal](../src/controller/equipment_journal.cpp) migrates checked v1 tokens to v2 run records. It uses v3 when reusing a slot would lose a pump port’s last token or cooldown timestamp. At boot, reserved or started runs become interrupted with unknown outcome. Marker as above. | Preserve failed records. No automatic replay of a recorded reservation. |
| `founder-devices` | `pump-budget`, `budget-used` | Checked v1 uses 32 bytes with three UTC day and duration pairs. A separate eight-byte marker survives removing a limit. | Affected daily limits stay blocked. Paused repair recovers readable reservations or reserves the day conservatively. |

### Clock, network and local controls

| Namespace | Key | Read and upgrade policy | Failure or absence |
| --- | --- | --- | --- |
| `founder-time` | `rtc-policy`, `rtc` | [Clock](../src/controller/clock.cpp) reads the legacy byte only when the checked two-byte policy is absent. | First boot enables calendar use. Damage disables it and blocks release. |
| `founder-time` | `timezone` | Two bytes hold a supported index and its complement. | Missing selects index zero. Damage blocks release. |
| `grova-fan` | `fan1`, `fan2` | [Fan policy](../src/modules/fan_policy.cpp) accepts validated v1 and checked v2. Saving writes v2. | First use persists defaults. A failed channel blocks release until repaired in Pause. |
| `grova-wifi` | `setup-key` | [Wi-Fi](../src/modules/wifi_ota.cpp) stores an eight-character Founder setup key plus terminator. | Verify generated replacements. An uncertain lookup or failed read blocks storage readiness. |
| `grova-wifi` | `credentials` | Checked station v1 or direct-mode v2. A compiled station fallback requires confirmed absence. | Invalid saved credentials require setup. Keep network secrets local. |
| `grova-wifi` | `station-ipv4` | Optional checked v1 record of 28 bytes. Includes the credential checksum, four IPv4 fields and an integrity checksum. All-zero network fields select DHCP. | Missing, invalid or mismatched records use DHCP. An invalid read reports an unconfirmed setting. The Wi-Fi key and credentials retain their previous formats. |
| `grova-wifi` | `ota-prefix` | Legacy text or checked v1. The changed name applies on the next boot. | Check the separate hostname diagnostic and retry the reviewed name. |
| `founder-mqtt` | `config` | [Broker](../src/controller/network.cpp) reads plain v1 or TLS v2 and checked v3 or v4 respectively. Saves use v3 or v4. | Broker unavailable on a bad load. Local operation is independent. |
| `founder-mqtt` | `inputs` | Binding JSON up to 512 bytes, v1 or checked v2. | Check input readiness before treating an empty list as confirmed. |
| `founder-oled` | `panel-v2`, `idle-v2`, `brightness-v2`, `pages-v2`, `language` | [Display](../src/controller/display.cpp) uses complemented values. Confirmed absence allows the legacy keys `panel`, `idle`, `brightness`, `pages`. | Defaults remain available independently of release. |

### OLED language

Choose **Menu → Settings → Language** on the encoder. Turn to select
English or Deutsch, then press to save. In German the path is
**Menue → Optionen → Sprache**. Hold to return home. A two-byte
complemented value in `founder-oled/language` stores the selection.
Missing or invalid data defaults to English without a repair write.
The GFX font uses ASCII labels. German numeric values use a comma.
Names, network details and technical identifiers retain their spelling.
The browser guide under Display can show the path in either language.
Changing the guide has no effect on the panel or on the event log.

## Comparing two builds offline

Run `tests/controller/run_tests.py` in each revision with its normal
compiler flags and `--save-app-harness .cache/host/<version>.exe` using
a different destination for each. An existing executable is preserved.
The option is available from the .438 software checkpoint. For an older
revision use its retained native `founder_app_tests` binary.

Pass the two trusted local host executables to
[`check_settings_upgrade.py`](../tests/controller/check_settings_upgrade.py).
Both must implement the plan, manual journal, automation, fan, backup,
bound sensor and interrupted restore fixture commands. Run
from the project root. The test writes temporary synthetic snapshots,
never device data.

```sh
python tests/controller/check_settings_upgrade.py .cache/host/433.exe .cache/host/438.exe
```

Each direction exercises 14 synthetic snapshots with 16 read cases.
The sensor cases distinguish the original binding, a changed identity and
legacy data. Equipment and virtual sensor restore tests interrupt a write
or its readback and check that outputs remain paused after restart.
An older reader may ignore new recovery metadata. This comparison alone
cannot establish that downgrading an installed Core is safe.

### Automated comparison with Founder .572

The PlatformIO workflow retains the current native application from the
controller suite and builds the reference harness once. It checks all
16 read cases in each direction and three failed boots. CI fetches the
full Git history without persisting its checkout credentials. The
[reference builder](../tests/controller/check_settings_baseline.py)
exports only local sources from the reviewed Founder .572 commit
`74e2c9d9a39111beda0745d1c0eedb4fccd0c80d` into a temporary directory.
It uses that revision's build helper and the ArduinoJson headers from
`grova_founder_s3`. The current branch and working tree stay in place.

After the standard PlatformIO build, use a fresh path for the candidate.
Skip the first command if you already saved the current harness.

```sh
python tests/controller/run_tests.py --save-app-harness .cache/host/current.exe
python tests/controller/check_settings_baseline.py .cache/host/current.exe
```

If a shallow clone lacks the pinned commit, the comparison fails with
its full ID. Supply the trusted history or import a verified Git bundle
containing that commit before retrying. The script never selects another
revision automatically. For other retained binaries use the two-build
commands above and below.

### Return to the original reader after failed confirmation

With two builds supporting the schema 3 journal and the pending boot
fixture, use the separate failure path. The first executable creates
the records and reads them again after the second executable leaves
the simulated slot pending.

```sh
python tests/controller/check_settings_upgrade.py .cache/host/522.exe .cache/host/536.exe --failed-boot
```

The paused schedule and daily budget fixtures must return byte-for-byte
unchanged. For the released schema 3 fixture only the Rest byte changes
to Pause. The original application must stay paused through a control
pass and accept a subsequent explicit release. The [host result](software-validation.md#founder-522-settings-after-a-rejected-536-boot)
covers application storage. A bootloader still has to select the correct
slot on hardware.

## Validation boundary

The [two-version equipment exchange](software-validation.md#checked-equipment-mappings-on-founder-434)
and [legacy, interrupted restore and default checks](MASTER_ROADMAP.md#offline-handoff-on-founder-425)
cover migration and write boundaries. The [63-pair matrix](software-validation.md#coordinated-restart-recovery-on-founder-438)
covers every nonempty subset of the six readiness failures on the host.
The [journal tests](software-validation.md#pump-journal-presence-on-founder-436)
and [daily limits](software-validation.md#daily-budget-history-on-founder-437)
cover reservations independently. The stores commit separately. An
interrupted restore can leave a mix of revisions that requires review.

On isolated hardware, save and compare a known mapping before and after
upgrade. Interrupt the first reservation, the two Pause writes, a
configuration change and the recovery block write on separate runs.
Record board, build, boot IDs, NVS results and the measured output trace
through restart and a due slot. Confirm that an unresolved reservation
cannot be repeated and that a verified repair still requires a separate
release. Host tests cannot establish electrical behavior or flash durability.
