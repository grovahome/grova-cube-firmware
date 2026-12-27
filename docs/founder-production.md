# Founder S3 profiles and production readiness

The three [application targets](../platformio.ini) share one hardware
platform. All three are for development or qualification. There is no
approved production image yet.

| PlatformIO target | Local access | Update path | Build input |
| --- | --- | --- | --- |
| `grova_founder_s3` | HTTP on a trusted LAN, no individual roles | Development ArduinoOTA under the normal station and boot interlocks | No device credential or publisher key |
| `grova_founder_s3_access` | Per-Core HTTPS, USB pairing and individual roles | USB only, ArduinoOTA disabled | `GROVA_HTTPS_DIR` with a private identity for one Core |
| `grova_founder_s3_signed` | Same local HTTP policy as the development build | OTA requires the pinned publisher's signature | `GROVA_OTA_PUBLISHER_KEY` pointing to the test publisher's public key |

The [build checks](../src/controller/build_profile.h) compare the effective
compiler flags to the selected PlatformIO target. They reject a combined
access and signed build. The signed target retains the standard
`firmware_build_env` value for compatibility. Verify its publisher pin
using [the signed release procedure](founder-signing.md).

Include the [VL53L0X notices](third-party/VL53L0X.txt) with any binary
distribution containing the driver. The first-flash package includes
them in `README.txt`. The OTA workflow includes a copy beside the channel
archive. Keep the notices with separately distributed signed images too.

Keep the entire [paired build](founder-https.md) private, including its
ELF, object files and caches. The release tools reject the `access-lab.`
version prefix and scan the application independently for the EC private
key format used by this profile. Packaging checks the application before
writing its bytes to staging. This check only covers the known PEM format.
It cannot certify that arbitrary build artifacts are free of secrets.

## Before combining the two security features

1. **Device identity and roles** · Define how to provision and recover a
   unique TLS identity outside the shared application image. Verify
   [pairing, revocation and offline recovery](founder-access.md#paired-lab-profile)
   on a designated Core and phone. Define how the administrator authorizes
   an update. The existing ArduinoOTA receiver has no paired user identity.
2. **Publisher approval** · Follow [SEC-004](founder-decisions.md#2-sec-004).
   Keep development and production signing separate. Qualify issuance,
   rotation, revocation and recovery with the responsible key custodian.
   Changing a catalog policy leaves an installed receiver's pin unchanged.
3. **Recovery and operating safety** · Measure memory and stop latency with
   concurrent HTTPS clients and MQTT. Exercise interrupted transfer and
   failed first boot separately on the [supervised bench](founder-bench-qualification.md).
   Verify configuration compatibility, inhibited outputs and a manual
   release after recovery. Hardware boot protection and flash encryption
   require separate qualification on designated devices.
