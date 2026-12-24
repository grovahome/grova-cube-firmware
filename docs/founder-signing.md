# Founder publisher replacement

[SEC-004](founder-decisions.md#2-sec-004) · 24 December 2026 · Offline qualification

The [optional signed profile](architecture.md#signed-founder-qualification-profile)
pins one Ed25519 public key. An installed receiver checks both the application
signature and the key embedded in the candidate. A correctly signed release
for a new publisher therefore cannot replace the old pin over OTA. A device
still running the old profile continues to trust its old key.

## Rehearsal with disposable keys

Run these checks in a trusted checkout with the normal host test dependencies,
OpenSSH with Ed25519 SSHSIG support and the libsodium development headers.
They generate temporary local keys and never contact a board.

```sh
python tests/controller/check_signed_ota.py
python tests/controller/publisher_rotation_test.py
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
