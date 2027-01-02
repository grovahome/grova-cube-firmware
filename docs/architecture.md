# Firmware architecture

See the [master roadmap](MASTER_ROADMAP.md) for the current audit, safety
and hardware gaps, feature matrix and implementation sequence.
The [Founder settings inventory](founder-settings.md) lists the per-store
formats, migration rules, release checks and recovery sequence.


## Current checkpoint — 16 November 2026

Current platform: GROVA Core ESP32-S3. Active development branch:
`main`. The current application is installed and includes equipment,
automation, daily scheduling, diagnostics, event history and backup/restore.
See [software validation](software-validation.md) for the latest recorded release.
The architecture below includes dated engineering notes; historical release and
branch names describe those checkpoints.

## Historical engineering record

### Founder ESP32-S3 application

Status: 2026-11-12. Development branch `codex/founder-pcb-bringup`, based on
corrected V1 baseline `5725652`. The V1 branch and freeze tag are unchanged.
The previous checkpoint was installed and Wi-Fi/LED/RTC checks are recorded in
[First start](board-bringup.md). The new [daily plans](scheduling.md)
and the configurable watering journal are installed from source `6dde7cb`
on the new board. Physical output/load acceptance remains open. The internal dashboard deployment is unchanged.

## Build and separation

`pio run -e grova_founder_s3` builds the integrated application and is this
branch's default. `grova_founder_s3_bringup` remains the minimal serial diagnostic
image. `grova_core_v1` remains a separate build for reference, not a target for
the new PCB. Platform 6.13.0 / Arduino 2.x supports the shared LEDC fan driver;
Arduino 3 migration is not required for initial S3 operation.

The [three application profiles](founder-production.md) share the same
board. The compiler checks each profile's access and OTA flags against the
selected target. The diagnostic build stays separate.

The S3 targets use 16 MB QIO flash and 8 MB Octal PSRAM. Check actual reported
memory on the PCB; a successful compile does not verify the fitted module.
The integrated target deliberately excludes old `main.cpp`, grow phases,
light/pump drivers, local runs, legacy web UI and legacy MQTT device discovery.
V1 local `secrets.h` and `board_config.h` are not read by the S3 application.
MQTT settings are entered through the local webapp instead of compiled secrets.

## Layers

- Board: `include/boards/grova_core_s3.h`, derived from the versioned schematic.
- Bus: `controller/i2c_bus`, a mutex-owned scope selects one TCA9548A channel and
  restores root isolation afterwards. No consumer selects channels on its own.
- Devices: `controller/devices`, one identity per root/channel/address. Supported
  drivers initialize, measure, retry and publish real sample timestamps.
- Signals: shared `modules/signal_registry`, values, source, unit, age, validity.
- Functions: existing fan device/arbiter/policy layers consume abstract signals;
  generic MOSFET and analogue output service has no pump or light roles.
- Application: neutral targets, Rest, persistence and validated command handling.
- Presentation/transports: OLED/encoder, local phone webapp and optional MQTT.

The current source selection is deterministic: SHT4x, AHT20, SCD41, then BME/BMP;
within each family root precedes mux channels 0..7. Temperature and humidity
may fall back independently. All detected instances are visible in the device
list. Automation binds to an exact source and quantity. The device service
resolves that pair directly, with sample time and quality, independently of
the selected alias. History and device status read the same measurement cache.

A physical source ID uses the confirmed driver model, bus position and address
(for example `SHT4x@ch0/0x44`). An unplugged source retains its original
timestamp during the freshness window. The exact reference becomes stale even
if the selected alias switches to another port. Moving a sensor changes its
source ID and requires explicit remapping. From Founder .543 a detected
SHT4x or SCD4x replacement keeps that ID but supplies no readings until
[explicit confirmation](api.md#sensor-replacement). The rule's missing
input policy applies to the exact source. Other channels stay independent.

On first successful identification the controller pins the serial after
releasing the I²C bus. The 27 positions cover the root and eight mux lanes,
each with SHT4x at 0x44 and 0x45 and SCD4x at 0x62. Each occupied position
uses a 20-byte versioned record with position, serial and checksum under
`founder-app/sensor-00` through `sensor-26`. Rediscovery reads the record
once per boot. Only initial enrollment and a confirmed replacement write
it. Check the previous identity before writing and verify the readback.
Unreadable or misplaced records block only that position.

The first observation after an upgrade without a record or after storage
erasure establishes the baseline. It cannot detect an earlier substitution.
The controller reads serials at initialization. A swap without a new probe,
or another device reporting the same serial at the same position, can go
undetected. Drivers without serials retain their position-based behavior.

### Founder signal ownership

| Resource | Writer | Readers and dependency direction |
| --- | --- | --- |
| Physical samples and same-device air values | `founderDevices` updates the device cache after sampling through a scoped bus transaction. | `readInstance` resolves an exact source and quantity. `readClimate` returns the cached air values for one device. Both report age from the original sample. |
| Seven selected signal aliases | Founder startup initializes the registry. Only the device service publishes a selected value or invalidates it. | OLED and status read the registry. Automatic climate preview accepts the selected temperature and humidity only when both belong to the same source. |
| Explicit temperature and humidity pair | `founderDevices::readClimatePair` resolves both sources at the caller's timestamp. | The preview and named climate nodes use the same resolver. A single-device pair reads its cached result. A mixed pair uses the older input time and checks quality and sample skew. |
| Named virtual values | `founderVirtualSensors` refreshes its bounded cache in validated dependency order. | Rule evaluation reads a named source by ID and quantity. History enumerates physical and named series. Profile candidates read source quality from each owner. |
| Equipment rule input | `founderAutomation::read` dispatches the stored binding to a named virtual value, per-device air VPD or exact physical measurement. | Equipment evaluates the returned reading and owns normal actuator demand. A change of selected alias leaves the rule bound to its original physical source. |

The V1 source filter selects its own sensor producer in `modules/sensors.cpp`.
The Founder application selects `controller/devices.cpp` and the shared
registry. Bring-up compiles only the diagnostic entry point. The
[cooperative loop](#founder-cooperative-loop) identifies when these resources
are serviced and the [PWM authority map](#founder-pwm-fan-output-authority)
traces normal, test and stop demands through the physical output driver.

```mermaid
flowchart LR
    samples[Physical and named readings] --> rules[Equipment plans and sensor rules]
    manual[Reviewed manual demand] --> equipment[Equipment assignment and mode]
    rules --> equipment
    equipment --> aux[Auxiliary output policy]
    equipment --> fans[Fan demand and device service]
    oled[Paused OLED test] --> test[Single active output test]
    test --> aux
    test --> fans
    aux --> digital[Three digital outputs and pulse cutoff]
    aux --> analog[Two analog setpoints on LEDC 2 and 3]
    fans --> pwm[Fan driver on LEDC 0 and 1]
```

The diagram shows assigned equipment. Direct auxiliary commands also enter
the auxiliary output policy, which checks channel ownership. Startup drives
the three switch pins, two analog setpoint pins and two fan PWM pins low
before enabling them as GPIO outputs. Since Founder .262 each of the four
LEDC channels also receives zero duty before attachment to its pin. The
pin state between electrical reset and firmware execution remains a bench
measurement. A timed digital
output uses its armed cutoff independently of later equipment passes. The
OLED test service selects one port and has its own Pause and stop gates.
The normal fan path and its stall response are detailed in the PWM map below.

## Founder cooperative loop

The [Founder entry point](../src/controller/main.cpp) runs the following
stages in order on each pass. A synchronous handler that takes longer delays
every later stage on that pass. For example, a slow HTTP response postpones
the next equipment and fan update. The armed digital pulse timer can cut its
GPIO independently. Its deadline counter and lag have separate telemetry.

| Status timing field | Work included, in execution order |
| --- | --- |
| `wifi_ota` | Service WLAN and OTA. |
| `sensors` | Evaluate the setup/trial and output gates, apply the output interlock, then service physical devices. |
| `clock` | Service time synchronization. |
| `display_input` | Poll the encoder, handle setup requests, navigate, then service the display and its supervised output test. |
| `web` | Service local HTTP, including synchronous response writes. |
| `serial` | Service USB commands with a budget of 80 input bytes per pass. |
| `mqtt` | Service the broker state machine. Connection work delegated to the MQTT worker has separate TCP, handshake and worker stack telemetry. |
| `control` | Check saved resume intent, evaluate named virtual sensors, service equipment and record its events, then sample history, service the fans and update the LED. |

The [application](../src/controller/app.cpp) publishes active-pass duration as
`loop_timing.last_us` and its since-boot maximum as `max_us`. Both exclude the
five-millisecond delay after timing ends. `max_loop_stage` and
`max_loop_stage_us` identify the longest stage **in the pass with the highest
total**. Each entry in `max_stage_us` is the independent peak for that stage
across all passes. These peaks can occur on different passes. A status response
can only include timings already recorded when the response was built.

After recording the pass, the [system monitor](../src/controller/system_monitor.cpp)
updates its latest three-second peak. An independent hardware timer on
group 0, timer 1 samples each core's scheduled task every 3,917 µs. Its
IRAM callback only reads task handles and increments internal RAM counters.
The output cutoff retains group 1, timer 0. A separate low-priority task on
core 0 reads chip temperature every five seconds. The loop copies its cached
reading under a short lock. Timer or temperature failures leave the affected
measurements unavailable. Since .593 the [monitor log](../src/controller/monitor_log.h)
keeps up to 24 hours of samples and the most recent warning incident in
PSRAM. If allocation fails, the [dashboard](system-monitor.md) records
samples only while visible. Network timing is measured in the browser.

### Founder overload behavior

* A Wire transaction uses a 40 ms timeout. The mux scope takes the
  bus lock for at most 100 ms of waiting. A transfer may involve
  several transactions. A failed isolation write blocks downstream
  access until the mux can be isolated again.
* Two HTTP input slots share one nonblocking read of up to 1 KiB per
  pass. A partial or idle connection expires after five seconds when its
  slot is serviced. If both are occupied, the TCP backlog can delay or
  refuse a new client, including a stop request. A stop takes effect at
  dispatch. The [HTTP ordering rule](api.md#current-founder-esp32-s3-api)
  cancels earlier partially read activations across that transition.
* An ordinary HTTP reply shares 250 ms of socket retries across header
  and body. An incomplete write closes the connection. Two dashboard
  transfers use separate slots and take turns. A third gets 503. An interrupted
  acknowledgement can follow an applied command. Check state before
  retrying, especially for pumps.
* From .592, the dashboard is one gzip member in flash. The encoder
  limits DEFLATE back references to 16 KiB. For an identity response
  the ESP32-S3 ROM decoder uses the same 16 KiB window for output and
  history. Each such reader reserves at most 32 KiB of PSRAM including
  decoder state. The window stays intact through partial sends and
  retries. Missing workspace gives 503 before the response starts.
  Gzip delivery reads flash directly.
* History GETs keep a single rendered response. The sender attempts up to
  four nonblocking writes of at most 16 KiB per turn, checks a 2 ms slice
  before each step and yields on backpressure. The sender checks for
  250 ms of inactivity and an overall limit of one second across turns.
  Rendering still runs synchronously. The TLS session
  stays with its socket through the close alert. A second history read
  receives a busy response without allocating another large buffer.
* Broker lookup and connection work run outside the control loop.
  Connected MQTT input reads at most 512 bytes per pass. Incomplete
  packets expire after one second. Ordinary session writes share 100 ms
  of retries per pass. An incomplete write drops the session.
* On .431 the main loop services a supervised port test between HTTP
  and MQTT send attempts and again on leaving the retry loop. The broker
  handshake worker has no such driver access. Analog and fan tests still
  rely on cooperative checks. A single driver call or scheduling stall
  can postpone them. These retry budgets do not bound the whole loop or
  provide a physical emergency stop.
* Armed timed digital pulses use their own interrupt. Inspect
  `timed_digital_cutoff`, the per-stage peaks and HTTP outcome counts
  separately. The [host regressions](software-validation.md#founder-431-overload-tests)
  cover simulated waits. Check jitter, actual switch-off and recovery
  under load on the bench.

## Firmware release trust boundaries

The offline Founder OTA selector accepts a trusted JSON manifest with
`format: "grova-founder-ota-catalog"`, `version: 1`, the Founder target
object and a `channels` object. Each `stable` or `beta` entry has a
`version`, local application `file` and lower-case `sha256`.
Stable versions use `vMAJOR.MINOR.PATCH`, and beta uses the existing
`founder-dev.YYYYMMDD.REVISION` version. Keep the applications alongside
the manifest. Create a catalog from verified images with
`python tools/create_ota_catalog.py releases.json --stable stable.bin --beta beta.bin`.
Include only the channels being published. The builder derives each entry
from the artifact's embedded version and SHA-256 and creates a new file.
For local distribution, add `--bundle` and use a new ZIP path as the
output. Input images may come from separate build directories. For example,
`python tools/create_ota_catalog.py channels.zip --bundle --beta .pio/build/grova_founder_s3/firmware.bin`
packages the verified bytes as `beta.bin` alongside `releases.json`. The producer stages and closes the complete file before publishing the final name. An existing destination wins. Windows uses a same-filesystem rename. On POSIX the destination filesystem must support hard links. An abrupt process exit can leave a private staging directory beside the destination.
Read the ZIP directly with `python tools/select_ota_release.py channels.zip --bundle --channel beta --installed-version founder-dev.20261209.328`. For signed bundles add `--publisher-key trusted-publisher.pub`. Both local manifests and bundles also accept `--installed-receipt preflight.json --board-id grova-core-7C4FADB7F060` in place of the typed installed version. If an installed receipt reports `schedule_resume_pending`, `schedule_run_enabled` or `pause_save_failed`, the selector requires JSON `false` for each reported field and copies it into `installed_observation`. Legacy receipts without those fields remain usable. If a receipt includes a checked chip revision, it must also contain the same observed integer revision. A command-line revision cannot replace missing evidence for a recorded check. The selector compares the saved boot observation, requires an embedded release version, and checks the ELF fingerprint when the versions compare equal. A saved receipt only describes the boot on which it was captured. The selector requires the embedded image version, validates the channel members and returns a receipt for the selected image. A beta-only bundle still requires explicit beta selection. The manual
**Package Founder OTA catalog** workflow builds the selected ref and
runs the recipient's selector on the finished ZIP for the requested channel before
attaching it as a workflow artifact. An invalid ZIP or a channel mismatch fails that step. A production publisher must establish trust
in the catalog separately.

Inspect the selected artifact with
`python tools/select_ota_release.py releases.json --installed-version v1.2.0`.
Stable is the default. Specify `--channel beta` for beta and
`--allow-channel-switch` when changing an installed channel.
The selector verifies artifact bytes and refuses same-channel downgrades.
The catalog builder and selector require distinct application SHA-256
digests and filenames for stable and beta. Filename comparison ignores
case so a catalog works on case-insensitive filesystems.
From Founder `.236`, the verifier extracts the version embedded in the
image and the selector compares it with the release label. Use
`--require-embedded-version` to require this evidence from every selected
artifact. The trusted manifest assigns the channel. Installation and
manual recovery still use the existing Founder flow.

To stage exactly the verified application, add
`--export-application selected.bin` to the selection command. This
requires an embedded version and a new file in an existing directory.
The selector retains the chosen bytes through signature, target, version
and optional digest and receipt checks. It compares the staged file
with the selected digest before publishing it with the same no-replace
rule as the catalog. Only the selected application is written. The JSON
result adds `exported_application`. Without this option the selector
still prints a report only. Export does not flash a controller or infer
that an earlier preflight is still current. The manual packaging
workflow compares this export with the input application before upload.

For a pump installation, use `--require-pump-records` when capturing,
selecting and comparing receipts. At selection this requires
`--installed-receipt` and `--board-id`. The receipt must include the
manual journal, scheduled journal and budget, including explicit unused
states. A typed version alone cannot establish journal compatibility.
Legacy receipts without these records remain selectable when the flag is
omitted. Supplied records are checked in either mode.

Two optional checks compare recovery files with the same installed
receipt before the selector publishes an application. Use either or both.
The selector reads `--installed-receipt` with the same parser as the
[offline transition check](history-backup.md#check-an-ota-transition-offline).
The 16 KiB limit includes any UTF-8 byte order mark. Duplicate keys and
non-finite numbers anywhere in the receipt prevent export.
If the receipt includes `boot_nvs` or `local_progress`, the selector
also validates the startup counts and checks saved phase and meter
values against their record revisions before export. If present,
`runtime_diagnostics` must have valid reset and memory data. Any boot
or ELF identifiers in the metrics must agree with the receipt. The
selector omits the metrics from its output. These optional observations
describe one capture and cannot establish continuity across a restart.

~~~sh
python tools/select_ota_release.py channels.zip --bundle --channel beta --board-id BOARD_ID --installed-receipt before.json --recovery-application current.bin --recovery-backup before.zip --export-application selected.bin
~~~

- `--recovery-application` checks a standalone binary for the installed
  build. The receipt must include its full application SHA-256, captured
  by `check_ota.py --application current.bin`. An all-zero digest stops
  selection even for an upgrade without a recovery file. The selector checks the
  local image structure and digest, embedded version, ELF fingerprint
  and any supplied chip revision. The result includes `recovery_application`.
  The binary digest identifies a local file. The running controller
  reports the version and ELF fingerprint.
- `--recovery-backup` verifies every member in a configuration ZIP and
  matches the manifest to the receipt, including Core, boot, revisions,
  digests and optional settings. The result adds `recovery_backup_version`
  to `installed_observation`. To capture both sets of evidence, include
  `--configuration-backup before.zip` in the same check as `--application`.

Keep the original files for recovery. The selector never writes to them.
Verify the controller again before a live update. File matching alone
does not establish publisher trust, slot recovery or compatibility after
a storage migration.

The offline selector can verify a detached OpenSSH signature over the
exact catalog bytes. Supply `--signature releases.json.sig` and
`--publisher-key trusted-publisher.pub` together. Obtain the Ed25519
public key through a trusted channel separate from the catalog. OpenSSH
verifies the signature in the `founder-ota@grovahome` namespace, and
the selector then checks the catalog label, target and application digest.
The receipt records whether signature verification was performed.

For a signed distribution ZIP, name the staged applications `stable.bin` or
`beta.bin`, create `releases.json` with the catalog builder, and obtain an
OpenSSH signature over that file in the OTA namespace. Run the builder again
with the same channel inputs, a new ZIP path, `--bundle`,
`--signature releases.json.sig` and `--publisher-key trusted-publisher.pub`.
The builder verifies the exact catalog against the supplied key before opening
the ZIP. The ZIP includes the verified signature as `releases.json.sig`.
Recipients supply their independently trusted key to the selector.
[OpenSSH signature verification](https://man.openbsd.org/ssh-keygen#Y_verify)

| Path | Development use and checks |
| --- | --- |
| Founder first-flash package | Assemble from a trusted checkout or obtain the package from a trusted source. The offline verifier checks target metadata, image headers, artifact SHA-256 values and agreement between the merged image and the standalone components. Local development packaging generates an unsigned manifest. Distributed packages can supply a detached signature which the verifier checks against the trusted publisher key. Use the merged image only for first flash on a blank Founder S3. |
| USB development and recovery | Identify the physical board and use the matching PlatformIO environment. The USB path allows locally built images. Automatic USB boot entry and manual BOOT/RESET are separate recovery paths. The [bench record](board-bringup.md#1-power-and-boot) tracks manual recovery qualification. |
| ArduinoOTA on the development LAN | Use a trusted development network. GROVA configures no OTA password. The framework checks the transfer against the sender's MD5, which provides a transfer integrity check. The application inhibits outputs when OTA starts. Verify the intended board and paused configuration before sending an application image. After reboot, check identity, the expected build and the same equipment revision. |

From Founder `.238`, ArduinoOTA starts only after a valid WLAN connection
in station-only mode. Opening the local setup access point or losing the
station connection stops the listener and its mDNS advertisement. OTA
becomes available after the access point closes and the radio confirms
station-only mode again.

From .442 the running Founder application checks the declared size and
the inactive slot before allowing ArduinoOTA to finish. It expects the
S3 layout and one Founder version record in the first segment. Earlier
builds without that record, including releases before .236, cannot be
installed over this path. Keep a known-good compatible application and
separately verify the USB recovery path before any supervised update.
Local development and USB recovery remain available. The version marker
is public and supplies no publisher authentication. Use trusted build
sources and the offline integrity and compatibility checks. The SDK
performs its image checks during activation.

For signed first-flash packages, use
`python tools/package_firmware.py --verify PACKAGE --signature MANIFEST.sig --publisher-key TRUSTED.pub`.
The signature covers the exact `manifest.json` bytes under the
`founder-first-flash@grovahome` namespace. The verifier checks it before
reading the image files. The manifest and each image must be regular
files in the package directory.
The first-flash manifest and OTA catalog share a 16 KiB JSON limit.
Duplicate fields and non-finite numbers, including numeric overflow
in nested metadata, invalidate the document.
The packager reads build components from the Founder environment under `PLATFORMIO_BUILD_DIR` when it is set. A relative build root is resolved from the project directory. `--skip-build` uses the same location. A missing component in that directory stops packaging.

Use `--verify PACKAGE --expect-application-sha256 DIGEST` to match the packaged application against the independent SHA-256 of the intended standalone build. This checks the exact bytes even when two packages independently pass their internal consistency checks.

The first-flash verifier requires data partition offsets divisible by four,
the minimum accepted by the pinned partition generator. The Founder
`default_16MB.csv` profile has no partition flags. A flagged table requires
separate qualification. The verifier checks that the partition table contains
one `nvs` settings partition with data type 1, subtype 2, offset 0x9000
and size 0x5000, matching the layout used by Preferences. The only supported application partitions in this package are `ota_0` and `ota_1`. An extra factory, test or OTA application slot fails verification even when the table and its checksums are internally consistent. The verifier also pins the two-sector OTA initializer shipped by the configured `espressif32@6.13.0` toolchain. Review this digest when upgrading the toolchain.

If a first-flash table declares `spiffs`, the verifier requires one data
partition of subtype 0x82 at 0xc90000 with size 0x360000. Older tables
without that name can pass package verification but provide no history
checkpoint storage. Founder .462 checks the installed table again before
mounting, including overlap and encryption. OTA preserves that table.

From .511 the unsigned Founder boot and OTA callbacks check the
application slot descriptors. Each must be an unencrypted app in
the 16 MiB flash range with a nonempty whole-sector length. Slot 0
starts at 0x10000. Slot 1 starts later at a 64 KiB boundary. Before
receiving the first block, the reported active and target slots must
be different and disjoint, and the declared application must fit the
target. Before activation the controller rechecks both slots and
compares the target address and size with the initial selection.
The offline package check also verifies the other partitions.

Production release acceptance needs an independently provisioned publisher key,
signed metadata binding the image digest to board profile and release
version, and an authorized recovery and key rotation path. Device-side
verification before activation is a separate acceptance gate. GROVA is
the [approved publisher](founder-decisions.md#2-sec-004). Keep production
keys separate from development keys and outside the repository, preferably
in a hardware security module. Assign custodians and test rotation,
revocation and recovery before production release. Secure Boot and flash
encryption qualification require a dedicated board and a tested USB recovery
procedure before any irreversible configuration change.

### Founder OTA buffer lifetime

From .539 both Founder application builds use a single 4,112-byte
allocation for the 4 KiB write buffer and the first 16 image bytes.
The updater holds these bytes back from flash until finalization.
The final progress callback requires the header to be present.
`Update.end()` restores it after verification. Reset frees the allocation
and clears the header pointer on success, abort and write failure.

The PlatformIO build checks the normalized SHA-256 of the pinned
Arduino `Updater.cpp` and generates a Founder copy under the build
directory. The installed framework, V1 and bring-up profiles stay
unchanged. Review buffer ownership and callback order before accepting
a different source digest. The [native regression](software-validation.md#founder-539-ota-buffer-cleanup)
exercises that copy with simulated flash.

### Signed Founder qualification profile

SEC-004 adds an optional `grova_founder_s3_signed` environment at .538.
The default Founder build and the USB recovery path remain available.
The profile changes no bootloader setting, partition table or fuse.
Production signing remains deferred. Use only temporary test keys for
qualification. Never provision a board using the key generated by the test.

Set `GROVA_OTA_PUBLISHER_KEY` to a trusted OpenSSH Ed25519 **public**
key file and build with `pio run -e grova_founder_s3_signed`. The build
requires the key on every invocation. The application identity records
the public pin immediately after the schema 3 reader tag. A signed
receiver requires both tags with the same key in every candidate,
including a channel change. A new key requires a separate recovery
decision. The existing installation still determines eligibility.
Two builds of the same version with different bytes cannot replace
one another by a same-channel reinstall.

For offline packaging, sign the standalone application in a separate
signing environment. The key used for signing stays with the signer.

```sh
ssh-keygen -Y sign -n founder-ota-image@grovahome -O hashalg=sha256 -f SIGNER firmware.bin
python tools/signed_ota.py firmware.bin --signature firmware.bin.sig --publisher-key TRUSTED.pub --output signed-transfer.bin
```

The helper checks the S3 image, version, publisher and the detached
[OpenSSH signature](https://github.com/openssh/openssh-portable/blob/master/PROTOCOL.sshsig)
over the exact file. It creates a new transfer file containing the
application followed by the 64 raw Ed25519 signature bytes. Only the
signed receiver expects that file. Keep using the standalone application
for release catalogs, recovery and `--failed-transfer-image`. The latter
checks a partial transfer's declared size including the trailer on a
signed receiver. A match gives no evidence of a completed signature check.
Catalog and first-flash signatures use their own namespaces.

The final progress callback hashes the [buffered header](#founder-ota-buffer-lifetime)
with the rest of the application, reading up to 512 bytes at a time
from the target slot. It checks the
fixed SSHSIG v1 message using [libsodium Ed25519 verification](https://doc.libsodium.org/public-key_cryptography/public-key_signatures)
before the updater restores the header. A missing header, read error,
wrong signature or incompatible identity aborts the transfer with
`IMAGE`. This check authenticates the update payload. A reachable client can
still initiate a transfer and cause writes to the inactive slot. USB
and the bootloader remain outside this control. Qualify timing, stack
reserve, activation and recovery on dedicated hardware before deployment.

## Founder OTA channel selection

From .452 the **running** Founder image checks the staged version
before activation. Stable uses `vMAJOR.MINOR.PATCH` and Beta uses
`founder-dev.YYYYMMDD.REVISION`. Both the selector and firmware compare
numeric components within a channel. A reinstall or an upgrade on that
channel needs no channel selection. An older version on the same channel
or an unrecognized version is refused. Keep the verified standalone
recovery image and a qualified USB path for manual recovery.

For a deliberate switch in either direction, select the desired channel
on the host with `--installed-receipt`, the expected board and
`--allow-channel-switch`. Beta also needs `--channel beta`. Verify the
intended file and obtain the exact version from the selection report.
On a paused Core with OTA ready, enter `ota select VERSION` on the local
USB console and check the echoed version. This permits only that label
on the next OTA attempt started within 120 seconds. Use
`ota select cancel` to withdraw it. Loss of maintenance readiness or
station service, restart, a failed transfer or completion clears the
selection. The console writes no setting and initiates no transfer.

From Founder .475 a same-channel, numerically equal release must use
the exact original label. For a reinstall the staged image's trailing
32 bytes must match the running partition digest cached at boot. A
missing digest or failed trailer read blocks that reinstall. Give a
changed build a new version.

From .514 a reinstall must also match the running image length and
every staged byte from offset 16 to the end. The running header
provides the segment count. Bounded segment lengths, checksum alignment
and the appended digest determine the expected length without using
the unused tail of the partition. The comparison reads both slots in
256-byte chunks only on a matching version. A failed read stops the
update in Pause. Measure the extra flash read time before qualifying
reinstallation on the bench.

From .517 the receiving application also walks the visible segment
headers before accepting a new version or a reinstall. Its pinned S3
ranges follow the offline image verifier. It checks load destinations,
shared IRAM and DRAM, mapped flash pages, alignment bytes, executable
content and a nonzero digest field. It uses sixteen range slots and
reads padding in blocks of at most 128 bytes. All-zero trailing bytes
before the checksum may also represent an empty alignment segment.

From .540 both Founder receivers read bytes 0–15 from the [updater
buffer](#founder-ota-buffer-lifetime) before finalization. They require the
ESP image magic, S3 chip ID and one to sixteen declared segments. The
declared count determines where checksum padding begins. The entry
point must fall inside an executable segment of this image. A reinstall
also compares the held bytes with the running header. A mismatch
aborts with `IMAGE` while the header is still absent from flash.

The SDK verifies the complete image after restoring those bytes.
Layout checks cannot authenticate the publisher or guarantee a
specific new build. Verify the source, digest and independent
[postflight evidence](board-bringup.md#board-1-ota-handoff-from-founder-451).
Hardware rollback and production trust remain OTA-001 and SEC-004 work.

### Compatibility with displaced pump guards

From Founder .485 a running controller with a loaded
[schema 3 journal](scheduling.md#pump-execution-and-interruption)
checks the candidate for the NUL-terminated ASCII tag `GROVA-PLAN:3`
immediately after the version's NUL in the first application segment.
An absent, truncated or unreadable tag blocks OTA activation, including
a selected channel switch. Unused and schema 2 journals do not require
the tag. The check reads the staged bytes and adds no persistent setting.

Use a current installed receipt containing `pump_records` for local
selection. The selector requires the same capability for schema 3 before
export. The offline comparison also checks it in the local image when
the capture receipt shows schema 3 and the boot changes, including
comparisons without a release catalog. A byte-identical copy of the installed application verified by
its application SHA-256 can still serve as the original recovery image.
Builds .481 through .484 already read schema 3 but lack the tag. The
selector therefore cannot verify a different build from that series
for a schema 3 installation. A typed version or legacy receipt without
journal evidence cannot establish the installed schema. Check it before
choosing a recovery image. The tag describes compatibility only. It
cannot authenticate the producer or guarantee a successful recovery.

## Founder OTA boot acceptance

The [approved OTA-001 policy](founder-decisions.md#3-ota-001) calls for
automatic return to the last verified compatible application after a
critical first-boot failure. Keep settings readable and outputs inhibited,
report the fault and require explicit release after recovery. Without a
compatible image, remain in maintenance with outputs inhibited. Physical
rollback still needs qualification. The current boot checks follow below.

The pinned Arduino core calls the weak `verifyRollbackLater()` hook during
`initArduino()`. Its default is false. It then calls the weak `verifyOta()`
hook for a pending image. That hook defaults to true, so the SDK can mark a
new image valid before GROVA initializes settings, outputs or local services.
The SDK state in status describes that bootloader record.

Founder now overrides `verifyRollbackLater()` and applies these gates:

| Startup state | Action |
| --- | --- |
| Running slot has no pending boot record | Use the normal boot and schedule recovery path. |
| Running slot is pending | Start with all outputs inhibited by the existing boot and Rest policies. Suppress saved auto-resume and revoke a previously stored release before calling the acceptance function. A regular paused bench update keeps the existing configuration and Pause. |
| Critical local initialization completed | Require the existing application, equipment, Pause, clock, fan and WLAN storage checks, the output drivers, and successful boot Pause. Evaluate at the end of `setup()`, before the first control, HTTP, MQTT, serial or OLED input loop. Only then ask the SDK to mark the slot valid. |
| Critical check, SDK acknowledgement or readback fails | Keep runtime Pause and latch the driver inhibit. From Founder .455 an SDK success must be followed by a successful read of the running slot as `valid`. Report the SDK state separately, even if the write landed and only readback failed. Any controlled retry or reboot requires a known recovery image and measured recovery. |

From .536 the same boot decision gates the ArduinoOTA listener and
transfer start. Arduino Update selects the other application partition
and can erase its first block during a write. While acceptance is pending
or has failed, that partition may hold the only working recovery image.
Station networking and local diagnostics stay available. An ordinary
interrupted transfer on an already accepted boot leaves the existing
Pause and output inhibit in effect and permits an OTA retry.

From .460 the controller also asks the SDK to verify the running app
partition at boot. A missing, unreadable or all-zero result prevents
confirmation of a pending slot. Ordinary status reads use the cached
result. The [Board 1 checks](board-bringup.md#board-1-ota-handoff-from-founder-451)
compare that observation with the intended standalone image on the host.
This adds a boot-time flash read. Measure its impact on startup before
qualifying loads. Production signature enforcement remains open.

The application must remain usable offline. Access-point setup, optional
sensors, a broker, an external time source and remote diagnostics are outside
this acceptance gate. Explicit release after accepted boot uses the existing
operator workflow. Separate qualification is required for fallback into the
previous application, with config readability on both versions, a verified
local recovery path and no attached loads. Preserve readable configuration
through the pending boot. Releases requiring irreversible migration need
their own migration and recovery procedure before rollout.

### Founder OTA return

Founder .542 implements [decision 3](founder-decisions.md#3-ota-001)
for a direct software restart between compatible builds. The
[ESP-IDF rollback states](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/ota.html#app-rollback)
distinguish a new application, first boot pending verification and a
confirmed application. The [pinned SDK implementation](https://github.com/espressif/esp-idf/blob/v4.4.7/components/app_update/esp_ota_ops.c#L602-L701)
checks the alternate boot partition before invalidating the running one.

1. On successful ArduinoOTA completion, a healthy, paused source with
   inhibited outputs checks that its slot is valid and the newly selected
   slot is new. It records both image digests, partition ranges and the
   OTA public key identifier (empty for unsigned development) in 220 bytes
   of retained RTC memory. Both builds must support the same layout and
   storage contract. Change the format before an incompatible migration.
2. On a failed first start, keep outputs inhibited. Require a saved Pause,
   the matching one-use handoff, exactly two separate slots, the selected
   candidate still pending, a valid previous slot with matching image digest
   and SDK rollback eligibility. A rapid restart sequence blocks the request.
   Record the return phase before asking the SDK to roll back once. If
   that call returns, retain the inhibit and report the failed request.
3. On return, check the selected, valid previous image and both ranges.
   The rejected slot must be invalid after the request or aborted if the
   bootloader returned before the candidate consumed the handoff. Report
   [the result](api.md) and start in Pause. Resuming needs a separate
   operator action and the usual readiness checks.

The checksum detects accidental changes. It grants no signing authority.
Older senders, missing retained bytes, a changed key or a power cycle
cannot authorize this application request. A rejected start then remains
in maintenance. The bootloader can independently select another image
on a later reset. Physical return and power loss require bench evidence.

## Output authority on the ESP32-S3

| Condition | Authority over the output | What happens on release |
| --- | --- | --- |
| OTA started | The OTA callback latches the driver inhibit and forces fans off before any storage write. From .440, accepting a payload also requires a confirmed saved Pause, healthy equipment records and an application update command. | Resume cannot clear the latch. Reboot clears the latch and a saved Pause prevents automatic schedule recovery. If storage failed, verify both records before reboot. See [restart checks](scheduling.md#save-and-restart-behavior). |
| WLAN setup required or connection trial active | The main loop forces runtime Rest and applies the setup interlock. The command handler and equipment service also reject starts. | Boot or runtime recovery still requires ready settings, ready outputs, valid time and saved run intent. An explicit Pause remains in effect until Resume. |
| Explicit Pause or Stop all | The application disables normal output requests, immediately stops active outputs, clears overrides and persists Pause. From `.205`, a global stop reaching the dispatcher can revoke automatic recovery even during an active Wi-Fi trial or OTA interlock. The separately supervised OLED output test can run only when its own conditions are met. | Resume reevaluates the current schedule. A pump occurrence already reserved or started stays consumed. The configured catch-up policy applies to eligible missed occurrences. |
| Released and ready | The equipment service accepts the assigned mode's request. A direct manual start cannot take over a scheduled pump. Only its owner can request a timed pulse through the generic driver. | The independent digital timer cuts off a pulse even while the application loop is stalled. |

An armed digital pulse retains its cutoff when the GPIO driver receives
another ON request. OFF still stops the output and clears the deadline
immediately.

### Clock requirements for Founder control

| Path | Current clock requirement |
| --- | --- |
| Local Pause and explicit Resume | The application checks storage, output readiness, provisioning and OTA state before release. A valid calendar is required for automatic recovery of persisted run intent. |
| Local manual level or bounded timed start | The equipment service checks ownership, mode, release and driver readiness. A timed start also requires its startup lock to expire and reserves its event ID before starting. Its cutoff uses monotonic time. |
| Daily plans and temporary overrides | The equipment loop requires a synchronized clock before applying the plan or override. Timed schedule occurrences additionally use the sampled date and persisted run ledger. |
| Sensor-controlled fans and equipment | A valid clock is the default gate. Enabled continuous outputs can explicitly opt in to operation during clock loss after observing a valid clock in the same release. Timed sensor pulses use the clock for cooldown and the occurrence token. |
| Remote MQTT commands | The application requires a request ID and valid future expiry. It checks the expiry against a synchronized clock before dispatching the command. |

For AUTO-009 each assigned output has one equipment owner. Its rules
resolve the normal request in the configured order. The first active
limit action takes precedence over normal demand, and a missing input
selects the configured fallback. A pump has zero fallback and cannot
take a local level override. A clocked local override on a continuous
port temporarily replaces the normal request. Driver interlocks and
device limits still apply. Inspect the source and `winning_rule` in
`automation_status`, the execution block, and the actual command
separately. For PWM channels the equipment layer forwards its chosen
percentage via `fan_setDemand` to the fan arbiter's manual input.
The low-level mode therefore cannot identify which rule won.
From Founder .456 [local action groups](equipment.md#local-action-groups)
expand to unique manual assignments on the current revision. They cannot
override an automatic owner. No saved rule gains another actuator.

#### Continuous sensor demand during clock loss

The setting is off by default and is stored per automatic continuous
output. The equipment pass must observe valid calendar time while
released with ready storage and drivers. Pause, setup, OTA, a fan
tachometer fault or an active override clear the affected permission.
Clearing the blocking condition while the clock is unavailable leaves
the affected automatic output off until valid time returns. Sensor age,
rule delays and curve updates use monotonic time. The configured sensor
fallback applies once the operating gates pass.

Any time window, weekday filter or date range makes the entire configured
condition calendar-dependent, even if another branch can evaluate true.
Timed sensor pulses, schedules, local overrides and recovery of persisted
run intent require the clock. A clock-independent path cannot release Rest
or consume a schedule token. On clock recovery, reevaluate the current
clock and readings, and preserve the timed run ledger's consumed tokens.

The host regressions cover the default clock gate, explicit opt-in, sensor
fallback, overrides, setup, tachometer faults and the timed run ledger.

### Founder PWM fan output authority

This applies to FAN1 and FAN2 in `grova_founder_s3`. The shared
[`fan_hw_driver.cpp`](../src/modules/fan_hw_driver.cpp) initializes the PWM and
tachometer pins and owns LEDC channels 0 and 1. The generic output service owns
the three switches and the two 0–10 V channels on LEDC 2 and 3. The Founder build
includes the shared fan stack. Its web and local controls enter through the
Founder application and equipment service.

| Path | Owner and decision |
| --- | --- |
| Normal operation | HTTP and MQTT `set_fan_manual` pass through [the application command handler](../src/controller/app.cpp). The OLED device screen uses `setLocalLevel`. [Equipment](../src/controller/equipment.cpp) owns assignments and selects one request per fan from a manual setpoint, a daily plan or a sensor rule. A local override can temporarily replace a plan or rule for up to 15 minutes. Plans, rules and overrides require valid time. The sensor rule's configured fallback is part of its normal demand when the operating gates allow it. |
| Normal request to PWM | Equipment hands the selected percentage to [`fan_setDemand`](../src/modules/fan.cpp), which updates the shared driver's RAM-only manual request on every pass, including zero when blocked. The driver's manual mode is the transport for Founder requests from all equipment modes. The shared arbiter checks tachometer fault and Rest before applying the ordinary running range. [`FanDevice`](../src/modules/fan_device.cpp) applies the cap, startup boost and ramp, monitors tachometer stall and writes through the hardware driver. |
| OLED Output Test in Pause | The [OLED](../src/controller/display.cpp) requires a ready display and explicit encoder input. The [test service](../src/controller/output_test.cpp) owns one active port across all seven outputs. It requires Pause, ready auxiliary outputs and equipment settings, with the output inhibit clear and WLAN setup AP, setup requirement and connection trial all inactive. Native PWM ports can be tested with or without an equipment assignment. The fan service also requires an enabled hardware channel and a clear tachometer fault. |
| Test request to PWM | The fan service gives the selected channel's test request directly to its existing `FanDevice`. For that channel, `fan_loop` services the test before ordinary arbitration, so normal requests have no effect while the test is active. The device still caps the request and applies startup boost, ramp and stall protection. The other fan follows ordinary Rest arbitration. |
| Test completion and cancellation | The OLED stops the test on operator stop or exit and when it detects a display failure. The test service checks its ten-second deadline, continued availability and driver state in the main loop. The fan loop drops the test when Rest is released. When a stall latches, the fan device writes zero in that update. The test service then clears the active port, and the fan service rejects a new test on the faulted channel while its latch is set. The deadline for a PWM test is cooperative and depends on the loop continuing to run. |
| Forced stop | Boot initializes both channels at zero. Failed OTA boot acceptance, explicit Pause or Stop all, and the ArduinoOTA start callback call `fan_forceOff`, which cancels a fan test and writes zero immediately to both channels. WLAN setup requirement or a connection trial forces Rest in the main loop. The test service also cancels during an active setup AP. Equipment's ordinary zero request applies to the normal path. For example, saving an assignment without toggling operation clears normal demand while a separate PWM Output Test can still run to its stop condition. |

Founder .565 grants the eight-second spin-up delay once per continuous
request at or above 30% with tachometer monitoring enabled. Once the delay
has elapsed, a full cycle of the 32-bit millisecond counter cannot start it
again. A reading below 100 RPM then latches a stall and cuts PWM in the
same fan update. The driver reports device fault priority immediately,
including during a paused test. Stopping or dropping below the threshold
resets monitoring for the next start. The fault still requires acknowledgement.

Since Founder .261, a running service test blocks release from the encoder,
HTTP and MQTT. A global Pause or Stop ends the test synchronously and clears
its port reservation. Zero PWM describes the controller command. Verify
actual fan stop, tachometer faults and stop latency with representative fans.
See the [deadline](software-validation.md#founder-pwm-port-test-regression) and
[stall](software-validation.md#founder-pwm-port-test-stall-regression) host coverage
and [hardware checks](board-bringup.md#4-peripheral-checks).

## Initial setup and controls

### Founder operating transitions

| Starting condition | Request or event | Result |
| --- | --- | --- |
| Released, including a local override | Accepted global Pause or Stop from OLED, HTTP or MQTT | Parks equipment, clears volatile overrides and forces fan demand to zero. The controller attempts to persist Pause. A failed write still parks the running controller and reports a fault. |
| Paused, ready and outside provisioning | Operator starts an OLED Output Test | One selected port may run under its service-test gates for up to ten seconds. Other assignments remain paused. This is the maintenance operation supported by this firmware. |
| Paused with an active test | A release is dispatched before the operator ends the test | Release fails. The test retains its existing deadline. A saved schedule awaiting automatic recovery reports `OUTPUT_TEST` while blocked by that test. |
| Paused with an active test | Global Pause or Stop | Stops the test and clears its reservation before returning. A fresh eligible release can subsequently succeed. A previously dispatched MQTT release remains subject to replay checks. |
| Released or testing | Mandatory WLAN setup, credential trial or OTA inhibit | The control loop parks normal equipment. The test service cancels when its availability or driver gate closes. OTA start also forces the fans off. |
| Fault-reset recovery | Saved operation had been released | Boot recovery revokes automatic release for a qualifying fault reset. A fresh release requires ready settings, outputs and boot acceptance. See [reset classifications](api.md#schedule-recovery-after-a-fault-reset). |
| Running schedule or sensor rule | Calendar becomes invalid | Calendar schedules stop. Eligible continuous sensor rules follow their [configured clock-loss policy](#continuous-sensor-demand-during-clock-loss). Monotonic test and override deadlines continue to age. |

Stop is a software command handled after command validation. An expired,
replayed or undelivered MQTT Stop cannot park a controller. A dispatched
Stop orders zero demand and permits a later deliberate release. Physical
emergency isolation requires an independent means of disconnecting the load.

From Founder .418, Wi-Fi uses a legacy compiled network only when storage
opens and the saved credentials are confirmed absent. Conflicting key
lookups and an unavailable settings namespace keep setup required and
block credential replacement. A conflicting OTA hostname lookup marks
that setting invalid and uses the default name until recovery.

Without saved valid credentials or a usable compiled network, the existing protected setup AP opens. OLED
shows SSID, generated setup password and AP IP. Connect the phone, open that IP
(or `/wifi`), enter the OLED setup key, scan networks and test credentials.
Only a successful connection with DHCP and successful storage replaces the old
network. The existing rollback, throttle and AP-interface restrictions remain.
This is Wi-Fi provisioning, not the final product onboarding wizard.

After joining the LAN, open the board IP for the neutral webapp: signals,
devices, both fans, three switch outputs, two 0-10V setpoints, RTC, targets and
MQTT configuration. CONFIG held for five seconds enters Rest and opens setup
without deleting the last validated WLAN.

The English OLED home screen shows the clock, operating state, climate readings
and Wi-Fi status. Turn the encoder to choose a view and press to open it. Press
again to return to the menu. Select Back to Home or hold the encoder to go
directly to the home screen. Climate shows the active temperature source and
sample age. When that signal drops out, the display keeps the last known
source and marks the sensor offline.

Operation confirms Pause all or Resume. The resume screen lists affected
schedules and sensor-controlled devices. OLED reviews bind to the equipment
revision, Pause state and operation generation used by HTTP. Resume also
checks the named sensor revision. Pending actions expire after 60 seconds
even in Always On. Save, Auto, Confirm and Run require a separate press
after transfer of the corresponding frame. A running test still stops
immediately on a press or a turn to zero.

The home screen and web overview preview the next regular timer
change. Paused schedules do not show an upcoming action.

Devices uses configured device and fan assignments. Turn to stage a change
and press to apply it. An automated device can be overridden for 15 minutes.
The override is volatile, preserves the automation settings and ends on
expiry, Pause or loss of the automation interlock. Adjusting an active override
keeps the original deadline. A timed device can be stopped from the OLED.
Stopping an automated timed device uses the same Pause all behavior as the web.

Settings saves brightness and the idle mode after one minute without encoder
input. Choose Screen Off, GROVA Saver, Always On or Carousel. Carousel rotates
read-only pages, gives active controller faults priority and returns to the
previous screen on encoder input without changing the selected item.
In Screen Off and GROVA Saver, each bit that rises in the controller's
active fault mask during idle starts its own 60-second timer. The warning
view stays open until the last of those faults clears or its timer expires.
A new fault cannot extend an earlier timer. The display keeps the encoder
inactivity clock separate so polling cannot renew a review or a wake.

Service → Output Test runs one physical connection at a time while operation is paused.
Select a port, turn to choose a level and press to start. Turn to change the
level during the test or press to stop. The test ends after ten seconds.
The existing output timer also cuts off the 5 V and 12 V switches. A connected
device's assigned switch or 0–10 V output remains under equipment control.
Fans use the existing ramp and tachometer fault handling.

The display probes 0x3C and 0x3D on the root bus and retries failed transfers.
The transport converts the 128×64 canvas to native 64×128 pages for SH1107.
System → Display stores the selected controller, rotation and line offset.
The supported controller profiles are SSD1317, SSD1306, SSD1312 and SH1107.

The application always boots in Rest and clears all five output commands.
Leaving Rest requires an explicit command and successful Rest persistence.
Rest/setup/OTA park generic outputs at zero. OTA also latches inhibition until
reboot and stops both fans. Entering/leaving Rest never replays generic output
values. Fan settings may persist, but Rest prevents applying them until release.
Fan hardware/device stall, boost, ramp and arbitration layers are reused.

Outputs use neutral IDs `OUT12_1`, `OUT5_1`, `OUT12_2`, `0_10V_OUT_1` and
`0_10V_OUT_2`. Switches accept 0/100 percent or a Boolean state. Analogue outputs
accept 0..100 percent (0..10 V nominal) using separate 5 kHz / 12-bit LEDC
channels 2/3; fan channels remain 0/1 at 25 kHz / 8-bit. The voltage shown is a
setpoint, not a measurement. These are general manual channels: no pump role,
automatic pump schedule or independent timed pump cutoff is assigned to them.

### Web navigation and shared status

The Founder web app has Overview, Devices, Sensors and System views.
The output safety banner and active warnings sit above the selected view.
The main navigation marks the active view. A settings warning opens
System diagnostics and focuses its content.

If the board becomes unreachable, the banners mark the current output
and warning states unknown. The release control stays disabled until a
status response arrives. Changing views only affects browser navigation.

## I2C devices

Native candidates currently ported from the previous line: SHT4x at 0x44/0x45
(serial/measurement CRC checked), AHT20 at 0x38, BME280/BMP280 at 0x76/0x77,
VEML7700 at 0x10, SCD41 at 0x62, LTR390 UV at 0x53 and VL53L0X at 0x29.
Each driver must initialize and obtain valid data before publishing a value.
Exact identity validation depends on the chip's identification protocol.
LTR390 UV uses the previous fixed conversion divisor, not a new calibration.

Discovery checks ready locations about every ten seconds and retries unready
locations about once a second. Sampling is staggered. For the climate and
light sensors, the previous successful
reading keeps its timestamp after a disconnect, CRC failure or short read
and becomes stale at ten seconds.
Selected-signal aliases continue applying that boundary during a root
scan. Both alias and exact sensor reads use the elapsed sample age.
An unplugged sensor leaves the live inventory immediately after detection.
While its cached sample remains fresh, the history capture keeps both the
raw measurements and the derived air VPD with their original age.

SHT4x timestamps a sample at the measurement request. A reply received
ten seconds or more later is discarded. The next pass can request a new
conversion. This also preserves the real time difference used when
pairing temperature with a separate humidity source.

AHT20 reset, calibration and conversion advance on separate sensor passes.
The mux scope is released between passes. A reading is timestamped at its
conversion request, and a phase that still reports busy after 250 ms is
retried through discovery. See the [AHT20 reference timings](https://www.aosong.com/userfiles/files/media/AHT20%20%E8%8B%B1%E6%96%87%E7%89%88%E8%AF%B4%E6%98%8E%E4%B9%A6%20A0%2020201222.pdf#page=8).

The [Bosch 280 driver](../src/controller/bosch280_sensor.h) checks the
BME280 or BMP280 chip ID before reset. Calibration, configuration and
warm-up run across separate passes with the mux released between them.
An NVM-copy bit still set at 250 ms triggers the normal reprobe. After
configuration readback, both variants wait at least 120 ms for conversion.
Each sample uses one checked burst starting at register 0xF7, eight bytes
for the BME280 and six for the BMP280. Only complete transfers enter the
Bosch floating-point compensation formulas. All channels in a burst share
one fine temperature and timestamp. [BME280 register reference](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bme280-ds002.pdf#page=27)

SCD41 checks for new periodic data at most once per second. A poll
with data still pending keeps the existing sample timestamp. A failed
read returns through stop and periodic restart before acquisition
resumes. [SCD4x periodic command reference](https://sensirion.com/media/documents/E0F04247/631EF271/CD_DS_SCD40_SCD41_Datasheet_D1.pdf#page=9)

VEML7700 writes shutdown, power-save and active configuration on
separate passes, then verifies the configuration on a fourth pass.
The first illuminance read waits for two integration cycles.

The [VL53L0X driver](../src/controller/vl53l0x_sensor.h) verifies the
three identification bytes at 0xC0 before changing registers. It reads
the factory reference detector map, applies the default tuning and runs
both reference calibrations across short steps. Each asynchronous wait
has a one-second timeout. The Core interleaves those steps with ordinary
discovery and releases the mux between steps. A single-shot measurement
uses the request time. Only a completed range with device status 11 and
30–2000 mm supplies `distance.mm`. Rejected results and detected disconnects
clear the last reading. A missing target must never look like zero distance.
The optional `SingleSensor::readingIssue()` explains a rejected shot in
the device inventory while the next one is pending. A successful shot or
driver reset clears the issue.
[Driver notices](third-party/VL53L0X.txt)

Same-address devices on different mux ports are separate instances. A root-bus
device with the same address as a downstream device cannot be isolated by this
hardware; downstream candidates at that address are excluded while root is present.
Sensor discovery starts probing downstream channels after the first complete
root inventory. Root transactions require an explicit address NACK from the
undetected mux or a successful deselect from a known mux. A timeout keeps
root access gated until the bus can establish its topology. After a known
mux error, a successful root deselect restores downstream access.
This does not certify live electrical hot-plugging or bus-short recovery.

### Adding a Founder sensor

For a fixed-duration, single-value I²C sensor with its own address, start
with the [driver kit](sensor-driver-kit.md). The [generator](../tools/new_sensor.py)
prepares an optional patch containing a protocol header, a catalogue entry
and the offline inventory update. The [conversion adapter](../src/controller/single_conversion_sensor.h)
keeps separate state per lane. The generated hooks reject identification and
sampling until the chip protocol is implemented. A host test applies the
patch outside the source tree and substitutes only the chip hooks.

The [physical measurement definitions](../tools/founder_sensor_contract.py)
own stable numeric IDs, wire units, MQTT limits, node suffixes, sample
values, input conversions, status environment keys and initial rule parameters. `SENSOR_BOUNDS`
can narrow the range for a particular model. The same distance signal
accepts 30–2000 mm on a VL53L0X and 0–100000 mm over MQTT. The dashboard
and controller validate proposed targets, limits and curve inputs before
saving. Boot still decodes previously stored rules unchanged. Review those
values before saving an older configuration again.

Run `python tools/generate_physical_signals.py` after editing the definitions.
Commit [the C++ header](../src/modules/physical_signals.h) and
[the browser definitions](../src/controller/dashboard/physical-signals.js)
together. CI runs the [contract tests](../tests/controller/physical_signals_test.py).
The generator's `--check` option detects stale outputs without rewriting them.

The [physical sensor catalogue](../src/controller/sensor_catalog.h)
defines probe order, I²C addresses, serial slots and the model name,
climate priority and physical signals. The scan covers the direct bus
and eight ports. Storage and the scan cursor use the same derived count.
The catalogue feeds source validation, measurement selection, status
and history. The dashboard reads each source's signal list. From .578
the [I²C guide](api.md#physical-signal-references) gets its model, address
and signal combinations from this same catalogue. Registering a new
single-value driver also makes it searchable. The on-demand descriptor
request reads cached and static data and performs no bus I/O.

1. For a compatible chip at another address, check for collisions and
   add its candidate. Preserve existing source names, order for tied
   priorities and serial slots. A new serial slot requires reviewing the
   [persisted binding format](../src/controller/sensor_binding.h).
2. For a new single-value chip, implement [SingleSensor](../src/controller/single_sensor.h)
   and include the header in the catalogue. Give the driver a static
   `Address` and register it once in `Candidates`. For example,
   `single<Vl53l0xSensor>("VL53L0X", SIGNAL_DISTANCE_MM)`.
   The catalogue allocates independent state per port and checks names
   and address collisions. The device loop already handles bus selection,
   retries, publication and expiry. Return `Ready` after identification,
   `Waiting` while `pending()` is true, `Sample` with the original timestamp,
   `Invalid` for a rejected result and `Failed` to re-probe. Keep
   `reset()` local so it also works after bus loss.
   The [TestLux host profile](../tests/controller/sensor_extension_test.cpp)
   demonstrates a second single-value driver in a temporary catalogue and
   tests independent ports, sensor loss and recovery.
3. Reuse an existing quantity where its semantics and unit match. The
   current cache holds temperature, humidity and one additional quantity
   per source. For new quantities review the registry, status alias,
   units, limits, translations and integrations. The first six physical
   quantities keep their numeric IDs. Rules and history use
   [tagged IDs](../src/controller/automation_policy.h) for later physical
   quantities so existing virtual and output slots keep their meaning.
   Portable profiles and external MQTT input types retain their own schemas.
4. Include the model in the independent [offline inventory](../tools/sensor_inventory.py)
   and run the [native controller suite](../tests/controller/run_tests.py).
   It compares both full Bosch inventories with the host model, address
   and unit lists. Check capacity, first reading, failure and recovery
   on the target hardware before claiming support.

## RV-3032 time

The disabled RTC setting suppresses calendar reads and writes. Backup
configuration runs at boot and retries independently, including while
calendar use is disabled. From Founder .253, switching the RTC on checks
the calendar immediately, including when NTP already supplies system time.

Dedicated driver uses UTC calendar registers, validates BCD/calendar/leap dates,
and refuses PORF, VLF and STOP states. RTC time seeds the system when valid.
An SNTP notification and the current wall clock must both carry a valid
timestamp before write-back is enabled. The loop checks the wall-clock
range again at each periodic write before converting it to the RTC format.
When an RTC appears after startup, the first successful read can seed the
system before a valid SNTP update.

From Founder .565, startup records the UTC epoch, monotonic uptime and
backup configuration in RAM only when the initial read sets system time.
Later probes, changes to the RTC setting and network corrections leave
this record intact until reboot. The [offline comparison](board-bringup.md#offline-rtc-comparison)
uses this record to exclude late recovery.

The paused controller can accept a manual UTC epoch through its local
API when valid NTP time is unavailable. Founder advances the chosen
epoch with the monotonic timer for the current boot. A later valid
SNTP update replaces it. Automatic RTC synchronization uses the system
wall clock after valid SNTP. An explicit paused command can also write
and verify a manual time on the RTC for later offline startup.
Calendar writes use STOP, full write, restart, flag clearance and readback.
The driver attempts to reassert STOP after a failed verification so
the next boot can reject an incomplete calendar write.

The RAM PMU mirror selects level-switching backup with charging disabled;
automatic EEPROM refresh is disabled in RAM so that setting remains active.
No EEPROM programming or battery charging is performed. Configure on every boot,
verify the battery and measure retention after real power loss.
RTC INT is not used for wake or interrupts by this application.
Register reference: [Micro Crystal application manual, rev 1.3](https://www.microcrystal.com/fileadmin/Media/Products/RTC/App.Manual/RV-3032-C7_App-Manual.pdf).

## Founder local access decision

On 15 December 2026 the project owner retained full access to the
operational interface for clients that can reach it. There is no
individual login, pairing code, role or session expiry for dashboard
commands. Treat network reachability as access to control and settings.
The protected Wi-Fi setup flow, direct-mode address and header checks,
browser origin checks, command validation and output interlocks still
apply. The same holds for the existing MQTT configuration and command
rules. Individual authorization remains deferred.

The [access matrix](founder-access.md) lists current HTTP dispatch
rules by interface and identifies the separate broker permissions.
The owner approved the [three future roles](founder-access.md#approved-local-roles)
on 18 December 2026. The existing LAN policy remains in force on
development devices.

The [separate lab profile](founder-access.md#paired-lab-profile) in .582
requires a USB-issued grant per client. Configuration, device control
and read access use different permissions. The S3 accepts HTTP Basic only
over [verified HTTPS](founder-https.md) on port 443. Two request slots
share a total limit of two TLS sessions with dashboard and history transfers.
Each handshake runs in a separate FreeRTOS task with its own deadline.
MQTT requires a TLS broker and a signed
command bound to a specific Core, boot, slot and sequence number.
Updates stay on USB in this profile. The separate [publisher rotation
exercise](founder-signing.md) uses the signed OTA build.

## API and MQTT

In [app.cpp](../src/controller/app.cpp), `executeCommand` parses the
request. In the paired profile it checks the role before and after
expanding a saved setting into a command. `admitCommand` checks the
command ID, boot session, timing and replay rules before `dispatchCommand`
selects the handler. Individual handlers enforce their device or setting
constraints.

The [operation record](../src/controller/operation_intent.h) stores each
32-bit word with its bitwise inverse. Pause and the oldest Run both use
eight bytes. Successive Run formats add the local equipment revision,
equipment fingerprint, timezone index and virtual sensor registry
fingerprint in eight-byte steps.
The decoder preserves which fields were present. New writes use an
eight-byte Pause or the complete 40-byte Run.

The Founder provisioning interface serves the setup page and WLAN API.
Operational routes are available on the normal LAN and on the protected
AP after an explicit direct commissioning. The direct interface uses
the AP IP as its HTTP authority and requires the local request header
for control. The provisioning interface returns 403 before serializing
operational data or dispatching a command.

GET `/api/v1/status` (alias `/api/status`) returns neutral capabilities,
per-instance device data, seven abstract signals, fan status and generic outputs.
POST `/api/v1/control` requires JSON and is disabled on the setup interface.
From `.203`, control and the three JSON POST previews reject a nonempty
browser Origin from a different scheme, host or port before reading the body.
Local HTTP clients can omit Origin under the existing LAN trust policy.
Commands: `set_rest_mode`, `set_output`, `set_fan_manual`, `set_fan_auto`,
`set_fan_policy`, `set_targets`, `set_display_config`, `set_rtc_config`,
`set_mqtt_config` (HTTP only).
On the local HTTP interface, `set_display_config` optionally accepts a
`controller` value of `ssd1317`, `ssd1306`, `ssd1312` or `sh1107`.
Old pump/light/grow commands are rejected, not redirected to a guessed channel.

The optional broker is configured locally (host, port, user, password). Empty
host disables MQTT. Broker password and WLAN setup key are absent from status.
The Founder ESP32 client and the MQTT protocol read use a one-second
timeout. Hostname resolution runs on lwIP outside the control loop.
TCP dialing and the MQTT handshake share one short-lived worker.
The control loop takes ownership after the worker completes, then
subscribes, publishes availability and services commands. WLAN loss,
setup and a broker configuration change invalidate a pending session.
The MQTT client requests its 32 KiB packet buffer before the first
connection attempt to a configured broker. An allocation failure waits
for the normal retry interval. Disabling MQTT requests the smaller
library-default buffer after disconnecting.
The device ID, setup SSID and OTA hostname use all six factory MAC bytes.
The older low-24-bit suffix could select only shared manufacturer bytes; the
S3 path now avoids that collision and does not impersonate Cube 001 or 002.
The controller uses `grova/v1/cubes/<id>/{telemetry,command,ack,availability}`.
The MQTT status snapshot omits the board IP and broker host, port and
username. It retains controller and boot identity for command binding.
The transport drops retained publishes before command parsing.
The command callback accepts up to 4096 bytes. Payloads with embedded zero
bytes or an unsuccessful full copy are dropped before command parsing.
Named virtual signals also have a compact snapshot topic documented in the
[Founder API reference](api.md#founder-mqtt-virtual-climate-signals).
Remote commands require `cmd_id` (max 47 bytes), nonzero `expires_at_s` and a
usable clock. The 16-entry recent-ID cache rejects recent duplicates.
From Founder `.204`, boot-bound MQTT commands carry a deadline within
60 seconds and reserve an ID in a separate 16-entry window before dispatch.
Only expired reservations can be replaced. The window tracks the greatest
clock sample used for reservation, so a backward correction cannot make a
released ID's previous packet timely again. Stops continue through the
ordinary command path even when all 16 reservations are in use.
From Founder `.200`, remote commands that release Pause, set device
demand, start a timed output, request positive fan demand or change
RTC configuration require the `boot_session_id` observed in status
or MQTT telemetry. Stop commands can omit it while keeping the existing
identity and deadline requirements. See the [client contract](api.md#current-founder-esp32-s3-api).
The new MQTT packet does not claim compatibility with old automation controls;
server hardware-profile/UI integration and Home Assistant discovery are pending.
Broker transport and local control retain the LAN-only trust model of the
prototype; no hosted authentication/TLS deployment is introduced here.

## First-board acceptance

1. Confirm manufactured schematic/BOM, rails, USB enumeration, flash and PSRAM.
2. Check GPIO46/RTC_INT: the schematic pulls it up through R58. Espressif requires
   GPIO46 LOW/floating when GPIO0 is LOW for joint download boot. Review the
   manufactured circuit with the PCB developer before relying on BOOT for first
   programming. Firmware cannot fix a reset-time strap before it executes.
   [Espressif boot mode reference](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/advanced-topics/boot-mode-selection.html).
3. Measure switch/0-10V/fan states during power-up, reset, Rest and OTA.
4. Run phone/OLED onboarding with good/bad credentials and power interruptions.
5. Attach AHT20/SHT4x on each mux port, test removal/reconnection and two equal
   addresses on different ports. Verify readings against a reference.
6. Confirm RTC UTC/NTP operation, battery switchover and power-loss retention.
7. Check encoder/CONFIG, both fan tacho channels and output stages under load.

These remain physical OPEN checks. Automated tests do not constitute acceptance.
Safety/Water Safety contact semantics, OneWire, ADC and RS485 application support
remain unassigned/unimplemented; their pins are documented, not falsely advertised
as active interlocks. No new automation engine or old pump role is enabled.

## Validation of this development step

- Integrated S3 application build passed: RAM 61,980 bytes; flash 944,585 bytes.
- Minimal S3 diagnostic and V1 reference builds passed.
- Previous 25 lifecycle scenarios, 16 Wi-Fi scenarios and production Wi-Fi
  HTTP authorization/throttle/interface checks passed on the final shared code.
- New host harnesses exercise production bus/RTC/output services, production
  command/status code and production device management. Cases include invalid
  BCD/calendar/PORF/VLF/STOP, torn calendar writes, mux selection failure,
  same-address sensors on two channels, sensor removal/CRC failure/recovery,
  setup/Rest/OTA output inhibition, wrong JSON types, expiry, duplicates,
  target-persistence failure and real sample timestamp retention.
- Embedded web JavaScript syntax passed. Headless Edge with simulated API data
  verified Rest restrictions, switch and analogue command payloads, no script
  errors and a mobile layout without horizontal overflow. This is UI simulation,
  not an ESP HTTP, radio or electrical test.
- CI now includes all three builds, Founder host checks and JS syntax; these
  workflow additions have not yet run remotely because this branch is local.
- No new firmware was uploaded; the internal GROVA working copy was untouched.

## First-board preparation 2026-11-12

The user confirmed controller SSD1317 and display size 64x128. A dedicated
controller driver replaces the SSD1306 assumption in both S3 targets; the V1
OLED driver is unchanged. The graphics canvas is converted to SSD1317 page
bytes, uses bounded I2C packets and checks ACKs on initialization and updates.
Offset/rotation are explicitly configurable because the controller alone does
not identify panel wiring. ACK means reachable/initialized, not optical proof.

References for controller/panel development:
- [Solomon Systech SSD1317 controller datasheet](https://www.displayfuture.com/Display/datasheet/controller/SSD1317.pdf)
- [Wisevision 64x128 SSD1317 panel reference, section 4.4](https://www.jx-wisevision.com/uploads/SPEC-X154-6428TSWXG01-H13-VER-A.pdf)
These are reference documents; the supplied module's vendor/part number has
not yet been established. The controller driver does not generate panel VPP;
the attached module must supply its own required OLED power circuitry.

USB console commands (newline terminated):
- `status`: full diagnostics without passwords, including OLED/driver readiness.
- `setup`: enter Rest, open recovery AP and print its existing setup credentials
  explicitly on the local physical USB console. Does not erase saved WLAN.
- `display 0 80`: save rotation/offset even before WLAN provisioning works.
  Rotations 1/3 provide portrait layout; choose the actual physical orientation.

A failed analogue PWM initialization now also fails reported output readiness
and overall health; positive generic output commands remain blocked. Hardware
readiness is not a measured output voltage. The firmware still does not claim
that every connected four-wire fan stops physically at a zero PWM request.

`python tools/package_firmware.py` builds the integrated target and writes an
ignored `dist/core-s3/` first-flash package with component addresses and
SHA-256 hashes. Run `python tools/package_firmware.py --verify dist/core-s3`
to check the package's declared target, offsets and files offline.
Use `--output-dir` when packaging into a separate directory.
For an existing package, .569 checks and backs up each managed file
before replacement and publishes the manifest last. A failed replacement
triggers rollback. If recovery fails, the error names the backup directory.
Use a single writer and wait for verification before distributing the
files. A power loss can interrupt a multi-file update.
The merged image starts at 0x0 and overwrites the intervening NVS range. Reserve it for the
first flash of a blank board. Use normal PlatformIO application upload/OTA for
subsequent configured-device updates. See [today's bring-up guide](board-bringup.md).

Validation on 2026-11-12: all three PlatformIO builds passed (integrated S3:
62,052 bytes RAM / 954,709 bytes flash). Existing 25 lifecycle and 16 Wi-Fi
scenarios plus Wi-Fi HTTP checks passed. Founder host checks additionally
exercise actual SSD1317 packet transmission failures and canvas conversion,
full-MAC name collisions through the S3 Wi-Fi/OTA path, display parameter bounds
and failed PWM initialization. Browser simulation passed for missing OLED,
SSD1317 setting commands, output readiness blocking, Rest and mobile layout.
All physical checks, especially the exact OLED panel mapping and GPIO46 reset
behaviour, remain OPEN. No device was uploaded to by these checks.

## Flexible device assignment 2026-11-12

The previously neutral output channels now have an optional persistent device
catalog/assignment layer. Raw commissioning controls are restricted to local,
unassigned outputs; device commands use profile-specific protections. See
[device catalog and assignment](equipment.md) for supported equipment,
5/12 V compatibility, 0-10 V control vs power, timed pump/valve cutoff, limits
and the remaining physical acceptance checks. Earlier no-role descriptions
above document the preceding migration stage. Automation stays deferred.

Validation for the assignment layer: Founder production driver/API tests passed,
including timer initialization failure, GPIO cutoff independent of the app loop,
assignment persistence/rollback, voltage/type/ownership checks and timed command
replay. The previous 25 lifecycle and 16 Wi-Fi scenarios plus production Wi-Fi
HTTP checks passed. Embedded JS syntax and a mobile Edge simulation using actual
production status JSON passed (selection/save payloads, retained drafts, assigned
output lockout, timed start/stop). All three PlatformIO targets passed; the new
S3 application uses about 63.3 kB RAM and 983 kB flash. These are local software
checks; no physical acceptance, upload, push or deployment was performed.

## Software acceptance before board arrival

The [Founder software acceptance record](software-validation.md) covers
empty first start, all implemented device profiles, fresh-process restart with
saved state, corrupt/unavailable storage, editor revision conflicts and lost
control/status responses. The preview now starts empty; demo assignments are
explicitly separate. Profile limits and missing monitoring are visible in the
UI/catalog. These checks do not close any physical acceptance item.

## OLED welcome animation

The integrated Founder target draws a 2.2-second monochrome G/leaf mark, staged
GROVA wordmark, CORE subtitle and eased progress bar once per boot. It uses a
small code-defined bitmap/font and the existing SSD1317 canvas; no image files,
NVS completion flag, animation delay loop or output commands are added. The bar
is decorative and does not certify hardware readiness. It fills shortly before
the welcome finishes, then normal status or Wi-Fi setup credentials take over.
The OLED Settings menu offers **Idle Pages** for carousel mode. Home, climate,
outputs and fans are enabled by default. The calculated air-values page can be
added. Each toggle persists immediately. At least one page stays enabled. An
unreadable or invalid page mask restores the four defaults. Warnings interrupt
the carousel regardless of the selection.

The display is primed before networking starts; subsequent frames are scheduled
from the regular loop at a nominal 100 ms interval. Actual I2C timing remains a
hardware check. Both logical 128x64 and 64x128 orientations are supported.

Encoder navigation skips the welcome, changing panel configuration cancels it,
and reconnecting an OLED later does not replay it. An OLED first found more
than eight seconds after display initialization goes directly to normal status.
The existing SSD1317 initialization wait remains unchanged.

Host tests cover frame bounds/progress/completion in portrait and landscape,
clock wrap, cancellation and late detection. A separate harness compiles the
production display service with deterministic canvas/I2C adapters and verifies
frame cadence, Wi-Fi handoff, user skip, disconnect/recovery and rotation change.
`tests/controller/run_tests.py --boot-frames path.json` exports the actual renderer
frames for a browser/GIF preview; it does not read or control a connected board.
The welcome is not yet optically verified on the physical SSD1317 module.

## Sensor binding checks at startup

Named virtual references can be checked against the loaded virtual sensor
configuration before the first automation evaluation. The equipment status
reports missing bindings separately from input quality. A configured virtual
sensor may still be warming up or waiting for its physical inputs.

Physical sensors are discovered asynchronously. The device cache assigns a
source ID after discovery. Before that point, a lookup miss can mean that
discovery is still in progress, the physical sensor is disconnected, or the
source and quantity do not match. Preserve stored physical bindings through
discovery and transient failures. The automation evaluator continues to apply
its existing missing-input behavior. The equipment status checks for impossible physical
bindings against the supported source and quantity catalog independently of
the discovery cache.
