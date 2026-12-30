# HTTPS on the paired Founder bench

**SEC-001 · access-lab.20261230.586** · This procedure covers the isolated
`grova_founder_s3_access` target. Use [USB pairing and local roles](founder-access.md#paired-lab-profile)
on a dedicated Core with loads disconnected. The regular development
firmware keeps its existing LAN policy.

**Keep this firmware private.** Every paired build contains one board's
TLS private key. This includes the generated header, object files, ELF,
application image and any copy in flash or a build cache. Keep them out
of Git, shared build artifacts, diagnostic uploads and firmware catalogs.
The release verifier rejects applications
with an `access-lab.` version even if the file is renamed. This is a
supervised TLS qualification method. Physical extraction,
production key storage and factory enrollment remain separate concerns.

## Choose the actual Core and addresses

Read the exact `cube_id` from trusted USB status at 115200 baud. Use all
12 uppercase hexadecimal digits after `grova-core-`. Plan the station
IPv4 address and any DNS name first. A DHCP reservation makes the station
address predictable. The certificate always includes the board's lowercase
`<cube_id>.local` name and the usual setup AP address `192.168.4.1`.

- Check the actual AP address shown by the Core. Firmware obtains it from
  `WiFi.softAPIP()`. If different, include it with `--ip` before building.
  Direct mode requires the literal AP IP in the URL.
- Include the station IP and any proposed new IP used for a numeric
  address confirmation. Each `--ip` adds one exact IPv4 address. A
  certificate issued for the old IP cannot validate a new address.
- Each `--dns` adds one exact ASCII hostname. Arrange local resolution
  separately. ArduinoOTA stays disabled. A certificate entry does not
  register an mDNS service. The tool accepts up to six additional names
  and addresses in total.

## Create a short-lived identity

Run the following on a trusted host from the repository root, using the
Python environment that runs PlatformIO. Replace the example board and
station address with the actual USB identity and planned address. The
destination directory must be new. Its parent must already exist.

```sh
python -m pip install 'cryptography[ssh]==50.0.0'
umask 077
export GROVA_HTTPS_DIR="$HOME/grova-lab-001122AABBCC"
python tools/founder_https.py generate \
  --board-id grova-core-001122AABBCC --ip 192.168.1.50 \
  --dns shelf.lab.example --days 7 --output "$GROVA_HTTPS_DIR"
python tools/founder_https.py check "$GROVA_HTTPS_DIR"
pio run -e grova_founder_s3_access
```

The [tool](../tools/founder_https.py) creates an independent P-256 issuer
for this one certificate. The issuing key is discarded in memory. Issuance
defaults to seven days and accepts one through thirty days. The validity
window allows five minutes of clock skew before issuance. Check the build
host and client clocks. Both commands print public metadata, including the
SHA-256 fingerprints of the DER certificates and the UTC expiry.

| File | Handling |
| --- | --- |
| `ca.pem` | Public trust anchor for this device. Transfer only through a trusted channel to the designated test client. |
| `cert.pem` | Public server certificate with board ID and exact names. Compare its fingerprint through a separate trusted channel. |
| `key.pem` | Private server key for this build only. Keep on the trusted build host. Never copy to a browser or broker. |

On POSIX the credential directory and key must be owner-only. Use a
private filesystem ACL on Windows. The build rechecks the key match,
P-256 certificate chain, roles, names and validity even on incremental
builds. Missing credentials stop the build. The generated
`grova_https.h` is local to the paired build directory. Keep the
environment variable set whenever PlatformIO rebuilds this target.

## Verify the endpoint

After a controlled USB flash, issue `access fingerprint` over trusted USB.
Check the returned `HTTPS certificate SHA-256` against `certificate_sha256` from the trusted
build record. A board ID mismatch keeps the HTTPS server disabled.
Use the AP IP for setup. Once the device connects, use a covered station
address or a locally resolved name. Trust only this Core's issuer for
this test. Different Cores can share the same AP IP. Avoid installing
a lab issuer globally or accepting browser certificate warnings.

After pairing an individual viewer on USB, this example uses the
certificate and its pinned public key to query a commissioned station.
`curl` prompts for the viewer password. Replace the address and username
to match the test.

```sh
openssl x509 -in "$GROVA_HTTPS_DIR/cert.pem" -pubkey -noout > "$GROVA_HTTPS_DIR/server.pub"
curl --fail --include --cacert "$GROVA_HTTPS_DIR/ca.pem" \
  --pinnedpubkey "$GROVA_HTTPS_DIR/server.pub" --user grova2 \
  https://192.168.1.50/api/v1/status
```

Verify the returned `cube_id`, firmware version and `X-GROVA-Role`.
For a phone, use an isolated test profile with the verified per-Core trust
anchor and remove that trust after qualification. If the certificate
expires or the names change, stop using that image, create a fresh
identity in a new directory, rebuild and use the controlled USB path.
Remove the previous trust anchor. Check and replace affected credentials
if the old private key or image may have been disclosed.

## Connection limits

This firmware uses the ESP32 SDK's mbedTLS server on port 443. It requires
TLS 1.2 or newer. The pinned SDK negotiates ECDHE-ECDSA with AES-128-GCM
and SHA-256. Builds with TLS 1.3 support also offer TLS_AES_128_GCM_SHA256.
The Linux host test injects backpressure during the actual close notification
so both protocol versions exercise the same deadline. A plaintext request cannot reach the application. The Core
does not listen on port 80. The setup page and station dashboard keep
the HTTPS scheme when the address changes. A new origin can prompt for
credentials again. Check the certificate before each login.

The two request slots and outgoing dashboard transfers together hold at
most two TLS sessions. An idle TCP connection has to send data before it
gets a handshake task and TLS record buffers. Negotiation has four seconds
within the five-second request window. A dashboard response has its own
five-second limit. From .569 this includes the TLS close notification.
If the socket is busy, the next page turn retries the notification
without resending the HTTP body or extending the deadline. The record
buffers use internal RAM on the pinned SDK.
Measure minimum free internal memory, the largest free block, loop latency
and output stop times with the broker connected and two browser clients.
A successful compile gives no runtime memory guarantee.

## Measure two concurrent sessions

On a commissioned station with saved Pause and disconnected loads, close
other clients first. Use the covered IPv4 address as `CORE_IP`, the board
ID from trusted USB as `BOARD` and the 64 lowercase hex digits from
`access fingerprint` as `FINGERPRINT`. Use the verified public issuer and
the username of a paired administrator. The tool prompts for the password
with terminal echo disabled. Keep it out of command arguments and logs.

```sh
umask 077
python tools/measure_paired_https.py "$CORE_IP" --ca "$GROVA_HTTPS_DIR/ca.pem" \
  --board-id "$BOARD" --fingerprint "$FINGERPRINT" --user grova1 > paired-memory.json
```

The [reader](../tools/measure_paired_https.py) verifies the trust chain,
IP, board name and leaf fingerprint on each connection before submitting
credentials. It only requests [memory diagnostics](api.md#paired-lab-profile).
It samples one session, two overlapping sessions, the remaining session
and a new session. Check for exit code 0 before keeping the JSON. A reboot,
unexpected session counts or an increase in setup errors, failures or
timeouts invalidates the run. The report omits credentials.

These four samples show free memory and the largest free blocks at the
time of each request. Handshake buffers may already have been freed.
Keep `physical_acceptance` open until separate measurements cover peak
allocation, concurrent phone use, loop timing and independent output stops.

## What the tests cover

Run `python tests/controller/founder_https_test.py` for the
[credential checks](../tests/controller/founder_https_test.py). They
exercise hostname and chain verification using TLS in memory, the
certificate window, key mismatch, missing files, replacement, local
permissions and explicit build selection.

Run `python tests/controller/check_paired_access.py --browser` with
the [Linux host dependencies](../tests/README.md). OpenSSL checks the
application over encrypted memory buffers. Mobile Chromium then connects
to the native application on a disposable loopback port using a separate
temporary trust store and two client roles. Both clients load the
dashboard and receive status. Only the administrator can issue the
tested command among those two clients. The same native endpoint runs
the four-sample measurement. Run
`python tests/controller/paired_https_measurement_test.py` for rejected
identity, framing, restart and counter cases. The independent Wi-Fi wizard
suite uses simulated replies for AP and station transitions.

Qualification on an actual phone and Core must still verify trust
provisioning, setup, handover, memory headroom, response times and
offline recovery.
