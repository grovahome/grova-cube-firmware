# Check archived Founder OTA rollback evidence

[OTA-001](founder-decisions.md#3-ota-001) · [Firmware return checks](architecture.md#founder-ota-return)

The [offline checker](../tools/check_ota_rollback.py) compares a preflight
backup, two standalone applications and the raw local status of a later
boot. Use saved files from an isolated bench. It reads no device, accepts
no credentials and issues no release or resume command.

## Choose the observed outcome

From Founder .542 the local status can report `ota_rollback`. Select the
marker you expect for the recorded test. Each command requires a matching
marker, a changed boot ID on the selected Core, the original silicon and
equipment revisions, saved Pause, seven zero duties and both analog
setpoints at zero.

| Expected marker | Required observation | Candidate identity |
| --- | --- | --- |
| `returned` | Previous valid slot, software reset, normal SDK boot, healthy settings and a matching recovery receipt | Local file only |
| `request_failed` | Rejected candidate on the other slot after a software reset, SDK still pending, rollback call returned | Running digest matched |
| `unavailable` | Rejected candidate without verified fallback, or previous valid slot with application decision `state_unavailable` | Running digest matched only on the candidate slot |

Both failure markers require `OTA_BOOT`, unhealthy status and closed OTA.
The checker keeps the SDK state and application decision separate.
A failed confirmation can leave a later SDK reading of `valid` while the
application remains inhibited. A power cycle can lose the handoff and
leave `unavailable` on the candidate. A return to the original slot
requires a software reset to consume the retained record.

## Required files

- Keep the original `before.zip` and corresponding `before.json` receipt
  from [the preflight procedure](board-bringup.md). The receipt needs
  `--application previous.bin --require-running-image --configuration-backup before.zip`
  with `--require-valid-slot --require-healthy --require-zero-analog-setpoints`.
- Retain `previous.bin` and `candidate.bin` as standalone application files.
  Keep signature trailers and merged first-flash images separate. The
  checker compares the original version, ELF fingerprint, application hash
  and observed partition digest. It checks the candidate's chip revision
  range, transfer size, release order, pump journal compatibility and
  matching publisher pin when present. A deliberate channel change needs
  `--allow-channel-switch`. Signature authorization remains a
  [separate check](founder-signing.md).
- Use the **raw** local `/api/v1/status` JSON from the later boot for
  `status.json`. The usual OTA receipt omits the rollback marker. A
  rejected application with closed OTA cannot supply a healthy receipt.
- For `returned`, include `recovered.json` from the same boot as the raw
  status. Its `check_ota.py` options need `--application previous.bin`,
  `--require-running-image --require-valid-slot --require-healthy`,
  `--require-zero-analog-setpoints --expect-reset-reason SOFTWARE`
  and `--equipment --virtual-sensors --dashboard-layout`. Match the
  preflight settings scopes and saved progress options. Review the
  matched and omitted scopes in the result. A blocked boot has no
  recovery receipt or configuration retention verdict.

## Run the comparison

Set `BOARD` to the independently selected Founder ID. Use the command
matching the recorded outcome.

```sh
python tools/check_ota_rollback.py before.zip before.json status.json \
  --board-id "$BOARD" --previous-application previous.bin --candidate candidate.bin \
  --expect returned --return-receipt recovered.json
```

```sh
python tools/check_ota_rollback.py before.zip before.json status.json \
  --board-id "$BOARD" --previous-application previous.bin --candidate candidate.bin \
  --expect request_failed
```

For a missing or unverified fallback, substitute `--expect unavailable`
in the second command. Exit 0 means the saved files agree with the
selected observation. Exit 2 reports missing or conflicting evidence.

## What remains open

A successful SDK rollback reboots before the rejected application can
report a completed rejection. The bootloader can also abort the candidate
before it consumes the handoff. Both paths can produce `returned`. With
`candidate_identity: local_file_only` the saved status establishes which
previous image is running. It cannot identify the attempted candidate
or prove that it ran. Preserve independent transfer and bootloader logs.

When a separate rejected status and a later normal recovery exist, use
the [recovery comparison](board-bringup.md) with
`verify_soak_update.py --verify-recovery --failed-boot`. A partial transfer
has its own [interruption check](board-bringup.md#interrupted-ota-bench-check).
Each result here keeps `physical_acceptance` open. Status samples cannot
show electrical behavior between observations, authenticate the files or
authorize manual release.

Run the synthetic two-slot regression without a board.

```sh
python tests/controller/ota_rollback_test.py
```
