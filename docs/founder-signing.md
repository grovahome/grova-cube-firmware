# Founder release qualification and publisher replacement

[SEC-004](founder-decisions.md#2-sec-004) · 24 December 2026 · Offline qualification

The [optional signed profile](architecture.md#signed-founder-qualification-profile)
pins one Ed25519 public key. An installed receiver checks both the application
signature and the key embedded in the candidate. A correctly signed release
for a new publisher therefore cannot replace the old pin over OTA. A device
still running the old profile continues to trust its old key.

## Qualify one release offline

Use the [release tool](../tools/qualify_signed_release.py) on a trusted
host with Python, PlatformIO and OpenSSH with SSHSIG support. This procedure
uses **disposable test keys only**. It prepares the same application for
first flash and OTA. The Python tool takes only a public key. An offline
signing station creates the three detached signatures. No step contacts a
device or changes the default Founder build.

### Prepare the authorization separately

On the review and verification hosts, obtain the approved OpenSSH Ed25519
public key and the current publisher policy through a trusted channel
outside the release directory. Keep the policy under independent change
control. The following example authorizes a single beta publisher. Replace
the placeholder with its 64 lowercase hexadecimal public key digits.

```json
{
  "format": "grova-founder-publishers",
  "version": 1,
  "channels": {"beta": "<approved raw Ed25519 public key in hex>"},
  "retired": []
}
```

To print the raw pin from an independently trusted public key, run the
following from the repository root with `PUB` set to its path.

```sh
python - "$PUB" <<'PY'
from pathlib import Path
import sys
from tools.manifest_signature import publisher_bytes
print(publisher_bytes(Path(sys.argv[1])).hex())
PY
```

An omitted channel is disabled. Assign a distinct test key to `stable` to
qualify a `vX.Y.Z` release. Development versions use `beta`. The two
channels therefore need separate test receivers under this policy. To
retire a publisher, remove its channel assignment, append its pin to
`retired` and distribute the new policy to every review and verification
host. Keep previous retirements. The checker rejects reused or retired
pins. An offline copy cannot detect a stale policy. A policy change alone
cannot revoke trust on an installed controller.

### Stage the application and first-flash image

Use a fresh build directory and a new request path outside the checkout.
Set `PUB` and `REQUEST` to absolute paths. Use the same build root for
PlatformIO and staging.

```sh
export GROVA_OTA_PUBLISHER_KEY="$PUB"
PLATFORMIO_BUILD_DIR="$(mktemp -d)" &&
export PLATFORMIO_BUILD_DIR &&
pio run -e grova_founder_s3_signed &&
python tools/qualify_signed_release.py stage "$REQUEST" --publisher-key "$PUB"
```

Staging checks the signed profile's ELF against its embedded fingerprint,
the publisher pin, flash layout and OTA size including the signature.
The output includes the merged first-flash image, its four components,
`manifest.json` and a single-channel `releases.json` naming `firmware.bin`.
The original S3 target stays the same. The manifest records the separate
build profile. Source commit and dirty state describe the checkout at
packaging time. They cannot establish build provenance.

### Review and sign the approved bytes

Have the reviewer check the source, build record, version, application
and first-flash digests before approving the exact `manifest_sha256`.
Send that digest separately as `APPROVED`. Obtain `POLICY` and `PUB` from
the trusted store. On the offline signing station, set `SIGNING_DIR`
to a fresh directory in a location controlled by the signer. Review
exports only the three checked files there, isolated from subsequent
changes to the request. Run the signing commands only after a successful
review. `TEST_KEY` selects the disposable signing key on this station.

```sh
python tools/qualify_signed_release.py review "$REQUEST" --publisher-key "$PUB" \
  --policy "$POLICY" --expect-manifest-sha256 "$APPROVED" --signing-dir "$SIGNING_DIR" &&
ssh-keygen -Y sign -f "$TEST_KEY" -n founder-first-flash@grovahome "$SIGNING_DIR/manifest.json" &&
ssh-keygen -Y sign -f "$TEST_KEY" -n founder-ota@grovahome "$SIGNING_DIR/releases.json" &&
ssh-keygen -Y sign -f "$TEST_KEY" -n founder-ota-image@grovahome \
  -O hashalg=sha256 "$SIGNING_DIR/firmware.bin"
```

### Verify the signed request

Return the three `.sig` files to the original request directory on the
verification host. Recheck the independently approved digest and the
current policy there. Supply a
fresh transfer path. Add `--chip-revision` with an observed S3 revision
to both review and verification when qualifying for a specific board.

```sh
python tools/qualify_signed_release.py verify "$REQUEST" --publisher-key "$PUB" \
  --policy "$POLICY" --expect-manifest-sha256 "$APPROVED" --output "$TRANSFER"
```

Only `verify` issues a signed transfer. It rechecks the first-flash
package, regenerates the exact expected OTA catalog, verifies all three
signatures under their own namespaces and appends the 64-byte signature
to the standalone application. Keep the JSON receipt with the reviewed
hashes. Only files covered by those checks qualify. Preserve the original
standalone image for catalog verification. The merged image is for blank
boards only. Device preflight, update eligibility and physical acceptance
remain separate. Destroy disposable keys after the rehearsal.

## Compare a signed boot offline

For an already authorized bench observation on `grova_founder_s3_signed`,
save the single JSON line from each of the USB commands `status` and
`security` during the same healthy boot in saved Pause. Record the expected
Core ID separately. The second command reads the ESP-IDF Secure Boot flag,
flash encryption flag and encryption mode. It changes no setting.

Use the independent publisher, policy and approval from the review above.
The [checker](../tools/check_signed_boot.py) verifies the signed request
again against the reported S3 revision and compares the resulting application
with the running image, ELF, version, publisher and Core identity.

```sh
python tools/check_signed_boot.py status.json security.json --board-id "$BOARD" \
  --request "$REQUEST" --publisher-key "$PUB" --policy "$POLICY" \
  --expect-manifest-sha256 "$APPROVED"
```

By default the comparison records disabled protection on a development
board. Add `--require-protection` for a designated, already protected test
device. That comparison requires both Secure Boot and release-mode flash
encryption. A successful match always leaves physical acceptance open.
These are device reports. They cannot establish a trusted boot chain,
manufacturing key custody or successful recovery. The signed OTA profile
does not provision either protection or create a ROM-signed bootloader.

## Rehearsal with disposable keys

Run these checks in a trusted checkout with the normal host test dependencies,
OpenSSH with Ed25519 SSHSIG support and the libsodium development headers.
They generate temporary local keys and never contact a board.

```sh
python tests/controller/check_signed_ota.py
python tests/controller/publisher_rotation_test.py
python tests/controller/signed_release_test.py
python tests/controller/signed_boot_test.py
```

Add `--platformio pio` to the first command to build the signed S3 target
twice. The second build uses a different temporary public key in the same
build directory. Keep both builds out of distribution. The matching
private keys disappear with the test directory.

The [callback test](../tests/controller/check_signed_ota.py) compiles the
production OTA callback twice against simulated flash. Both receivers
accepted their respective signed application. Each refused the other
publisher's transfer. The replacement receiver also refused its own
application signed by the retired key. The host checks observed 12 and 9
rejections respectively, including the existing header and read-error
cases. The callback kept outputs inhibited on rejection.

The [ten archive tests](../tests/controller/publisher_rotation_test.py)
use synthetic status files. They cover the approved key, retired list,
catalog and transfer signatures, board and application identity, stored
Pause, new boot, rollback, version order and CLI parsing. The transfer
digest in the report matched the output of the signed transfer packager.

## Check archived evidence after physical reprovisioning

Use this check only after a separately approved lab procedure. Keep the
prior standalone application and local JSON status from both sides of
the change. Keep the replacement catalog beside the standalone application
named in its channel entry. Obtain the approved public key and the full
list of retired public keys independently of the distribution files.

```sh
python tools/check_publisher_rotation.py before.json after.json \
  --board-id "$BOARD" --retired-key retired.pub --publisher-key replacement.pub \
  --prior-application prior.bin --catalog releases.json \
  --catalog-signature releases.json.sig --image-signature beta.bin.sig
```

Repeat `--retired-key` for each retired public key. The previous pin must
be on this list. The replacement must be absent. The
[checker](../tools/check_publisher_rotation.py) verifies the signed catalog
and the exact image using their distinct OpenSSH namespaces. The selected
application must carry the approved pin, fit the signed receiver and match
the recorded running image, ELF, version, chip and catalog entry. It
requires the same channel and allows a newly pinned rebuild of the same
version for this physical recovery check. Existing OTA reinstall rules
remain in force.

Both local `GET /api/v1/status` captures must identify the same Core, chip
revision and equipment revision in distinct boots. Each must report a
healthy, OTA-ready controller in saved Pause with seven outputs and both
analog setpoints at zero. Capture after the boot has settled. The check
accepts a valid slot or an SDK state of `not_recorded` after USB recovery.
A pending boot, rollback or inconsistent acceptance record blocks the
comparison. Preserve the boot evidence separately.

Exit 0 prints a JSON comparison including both application identities,
the catalog digest and the expected signed transfer digest. Exit 2 reports
missing or conflicting evidence without a receipt. The check reads local
files only. The reported pins and file digests cannot authenticate the
observations or show that a recovery operator had physical custody.

## Production checks still open

Before a production change, record the authorized custodians, independently
approved replacement public key and release scope. Retire the previous key
from signing and distribution, account for every receiver still trusting
it, and arrange a trusted recovery path for each. Validate the recovery
procedure and configuration preservation on designated boards before
changing any production trust settings. A merged first-flash image erases
settings and belongs only on a blank board.

The rehearsal establishes behavior of the signed profile and the offline
checks. Production key custody, fleet-wide revocation, actual USB recovery,
Secure Boot and flash encryption still require separate qualification.
Founder development builds retain the existing open update policy.
