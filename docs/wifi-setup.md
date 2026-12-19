# Local Wi-Fi setup

Status: 2026-10-06. OTA-installed on Cube 002 / PCB v1 only, on the
`grova-core-v1` line. Cube 001 stays frozen.

## Setup language

From Founder .477, the setup page offers Deutsch and English. The
choice applies to this page on the current browser origin. Changing
it leaves credentials, pending trials and the Core's display language
alone. The page remembers only the language preference. When browser
storage is disabled, German is the default on the next visit.
Changing to another address can also start a new preference.

## Confirming a network change

From Founder .478 a successful `POST /api/v1/wifi` returns HTTP 202
with `ok: true` and a random `attempt` of 16 lowercase hexadecimal
digits. The same value appears in `GET /api/v1/wifi` through the trial
and its result. Rejected submissions preserve the last value. It
changes on the next accepted credential trial and is absent after
restart. This public correlation value grants no access.

Wait for a matching attempt, the selected SSID, `state: saved`,
`testing: false`, `connected: true` and a usable IPv4 address before
following the dashboard link. When reusing a network name, an earlier
success may still describe the old password. A missing acknowledgement
or a different attempt leaves the change unconfirmed. Check the Core
before retrying. The browser never resubmits the credentials by itself.

## Founder direct access

On a Founder controller in first-time setup, join the password-protected
GROVA Wi-Fi network and choose **Direktmodus starten**. The controller
persists Pause before saving direct mode. On Founder .397 and later,
a Pause saved during initial setup also cancels a pending schedule
release from boot. Review and explicitly release the plans after setup.
Open the controller at the
displayed IP address. The dashboard, history, configuration and local
controls work over the AP. From `.186`, the first-time link guides you
through device assignment, optional profile review and the existing
operation review. You can go straight to the overview for monitoring.
When the controller can accept manual time, the guide links to the
clock settings. The optional hardware-clock checkbox saves the confirmed
time for offline startup when the RTC is enabled and detected. Calendar
actions still require valid time.

The AP and its saved password remain available after reboot. Its IP and
password appear on the OLED under Settings → Network. To add home
Wi-Fi, open the WLAN page in the web settings. Timeout or a failed
credential write keeps the direct configuration. The new network must
provide a stable address before its credentials replace the direct record
and the AP closes. The brief grace period shows the new address.

The Founder AP uses its per-controller WPA password. In direct mode,
operational HTTP accepts requests received on the AP with its literal IP
as the Host. Direct control requires `X-GROVA-Local-Request: 1` in addition
to the regular JSON content type. The web application supplies that
header. AP clients share the local operator trust of the development
controller. Individual credentials and roles remain open. OTA and
broker connections use the station WLAN after a successful handover.

## Founder station address changes

On .446 a Wi-Fi trial requires two consecutive seconds on the same
assigned IP. An address change restarts this interval within the original
30-second trial. A commissioned station refreshes its OTA and mDNS
registration when its address changes, keeping the same per-device
hostname. Check the current address on the controller. Cached DNS
answers and existing connections can still refer to the old address.

Before changing settings, compare the device ID. A .445 or newer
dashboard remembers the first ID seen on the page. A detected change
blocks controls until reload. Older servers can ignore the request
header. See the [local API](api.md).

### Recovering a local name conflict

If the same name appears at multiple addresses, stop using that
name. Check both GROVA names and station IPs on the displays.
Open the intended Core by numeric IP, verify its board ID and
confirm Pause. In **System → Erweitert → Lokaler OTA-Hostname**
save a different prefix. The current label remains active until a
planned restart. The MAC suffix remains part of every label.
A prefix change on one device leaves the other's settings intact.

After the restart, verify the new name and ID from the same LAN.
The optional [OTA check](api.md) accepts `--expect-ota-hostname`
and `--verify-local-name` with the numeric origin. Repeat it on
the second controller and allow for the OS resolver cache. A
duplicate numeric address must be resolved on the network first.

### Optional fixed IPv4 address on Founder .450

DHCP is the default. Use this procedure only for an already connected
Core with an available address outside the router's DHCP pool.

1. Pause operation and finish any output test. Note the per-device
   GROVA name, password and current station address on the OLED.
   Open **System → WLAN einrichten oder wechseln** at that address.
2. Expand **IPv4-Adresse im Heimnetz**. If the page opened by name,
   follow the numeric address link. Compare the GROVA name on the
   page with the one on the display before entering the setup password.
3. Enter a private IPv4 address, dotted subnet mask, gateway and DNS
   server. Reserve the setup subnet 192.168.4.0/24 for recovery.
   Select **Adresse testen**. After the trial starts, follow the new
   address link. The link contains the expected device name. Enter
   the password again only after verifying the destination.
4. Confirm **Feste Adresse speichern** within two minutes. The button
   becomes available after two seconds on the candidate address.
   Confirming saves the profile for the current WLAN credentials.
   The timer starts with the request. Reloading does not extend it.
5. If the new address fails, let the trial expire. Check the current
   OLED address and reconnect. A reboot before confirmation uses
   the prior saved settings. An uncertain storage result requires
   checking the saved mode on the device. **DHCP wieder aktivieren**
   clears the fixed profile and requests an automatic address.

The link is a convenience for matching supporting setup pages.
Check the physical device before entering a password. A wrong or
legacy destination could serve an unrelated page. Access by IPv4
alone does not establish an authenticated device identity.

A fresh WLAN credential trial uses DHCP. The firmware retires the
old static address before saving replacement credentials. A failure
between those two writes can leave the old WLAN on DHCP. Earlier
firmware ignores the separate static profile. Review the active
mode when switching firmware versions. An explicit setup request
on the controller remains available for local WLAN re-provisioning.

## User flow

1. With no valid saved or compiled network, the Cube starts a protected
   `GROVA-XXXXXX` access point. Pump, light and fans stay in Rest Mode.
2. The OLED remains awake and displays the setup SSID, its 12-character
   password and the actual AP IP (normally `192.168.4.1`). Connect a phone to
   this network, accept staying connected without Internet, then open that
   IP using HTTP. Captive-portal detection may open the page automatically.
3. Enter the same setup password on the page, scan for 2.4-GHz networks or
   enter an SSID manually, then enter the home Wi-Fi password.
4. The Cube tests the connection for up to 30 seconds. A connection with an
   assigned IP must remain up for two seconds before credentials are saved.
   Internet, NTP and the GROVA backend are not required for this test.
5. The page and OLED show the station IP. Rejoin the home network and open
   that IP to use the existing ESP webapp. The setup AP closes after one
   minute of station connectivity. Initial setup leaves Rest Mode enabled.

The home Wi-Fi password is never displayed on the OLED or returned by the API.
The setup password is generated once and saved in NVS; it can later be printed
on a device leaflet. It is also available on the OLED System page for later
network changes through `/wifi`. Without an OLED, the device-specific setup
password must be supplied separately. Leaflet production is not implemented.

## Persistence and recovery

- A valid saved record takes precedence over compiled `WIFI_SSID` / `WIFI_PASS`.
  Compiled credentials remain a migration fallback for existing devices only
  when no saved record exists. New-device builds should leave them empty.
- Invalid saved records trigger setup, rather than silently selecting an old
  compiled network. Firmware upload alone does not clear existing NVS settings.
- A transient read error on an existing setup key blocks provisioning writes
  for that boot. The stored key is preserved. An automatically generated
  password during this fault is temporary.
- Candidate credentials stay in RAM until the connection is validated.
  A timeout or reboot before the write preserves the previous network.
  Saving a network, direct mode or a new setup key requires exact readback.
  When a save cannot be verified, the firmware reports failure and retries
  the previous network if available. The bytes that actually reached NVS
  determine the choice on the next boot.
- After 60 seconds without Wi-Fi, the setup AP becomes available for recovery.
  An ordinary network outage does not put an existing run into Rest or reset it.
  Losing Internet while still connected to Wi-Fi does not start setup.
- Station reconnection retries every 30 seconds. Scanning is asynchronous,
  limited to once per 10 seconds, and blocks credential submission while active.
  Failed AP starts retry no faster than once per 10 seconds.
- AP and station share the ESP radio. Joining a different channel can briefly
  disconnect the setup client; reconnect if needed.

## Scope and security

Setup handles Wi-Fi only. Core naming, timezone, server pairing, factory reset,
enterprise Wi-Fi and additional settings are outside this change.

The AP uses a per-device random password. Scan and credential-write endpoints
require that password in `X-GROVA-Setup-Key`, with a 30-second lockout after five
failed attempts. No CORS permission is granted. Responses contain no passwords.
SSID rendering uses text nodes and JSON escaping. Provisioning AP HTTP clients cannot invoke
the existing control/configuration write routes. Initial setup also blocks MQTT
control and encoder actions; normal operation resumes only after configuration.
On Founder `.169` and later, ordinary status, history, snapshot and
preview routes also return 403 on the setup interface. Provisioning
uses its own WLAN status and scan routes.

This is local HTTP and ordinary NVS storage, not HTTPS or encrypted flash. The
home LAN and people with physical access to the OLED remain trusted. Existing
LAN webapp/OTA access controls are unchanged. Record checksums detect corruption;
they do not provide encryption. A complete NVS erase regenerates the setup key
and invalidates any previously printed leaflet.

## HTTP request errors

Rejected Wi-Fi requests include an `error` identifier and the existing
human-readable `message`. Provisioning status remains available from
`GET /api/v1/wifi`.

| Identifier | HTTP status | Condition |
| --- | ---: | --- |
| `WIFI_SETUP_REQUEST` | 403 | The setup access-point request is missing its local header. |
| `WIFI_SETUP_KEY` | 403 | The setup key is missing or incorrect. |
| `WIFI_SETUP_THROTTLED` | 429 | The setup key retry window is active. |
| `WIFI_SETUP_REJECTED` | 400 | Submitted credentials are invalid or the setup service cannot start the trial. |
| `WIFI_SCAN_UNAVAILABLE` | 409 | A scan cannot start in the current setup state. |
| `WIFI_DIRECT_ADDRESS` | 403 | The request did not reach the direct controller address via its access point. |
| `WIFI_DIRECT_INTERFACE` | 403 | The direct-mode setup action requires the setup access point. |
| `WIFI_DIRECT_UNAVAILABLE` | 409 | Direct-mode setup cannot be saved or started. |

## Validation

- `python tests/host/run_tests.py`: 25 lifecycle scenarios, 16 Wi-Fi scenarios
  and the HTTP integration harness pass against production module code with
  mocked radio, time, transport and storage adapters.
- Coverage includes first boot, compiled migration, saved precedence, failed
  replacement, write errors, reboot during a trial, DHCP requirement, invalid
  records, recovery without run reset, scan conflict, timer wrap, failed AP start,
  setup-key persistence failure, authorization/rate limiting and SSID escaping.
- Embedded JavaScript checked with Node: parsing, form submission/header,
  password-field clearing, state changes, station link and literal SSID rendering.
- `pio run -e grova_core_v1`: successful; RAM 56,192 bytes, flash 1,033,593 bytes.

Open hardware checks: OLED legibility; Android/iOS captive-portal behaviour;
real scan/channel changes; wrong password and missing DHCP; power loss during
NVS writes; reconnect after router restart; outputs off during first setup;
continued local run during network loss. These physical acceptance checks remain open.

## OTA verification 2026-10-06

Transferred the verified application to Cube 002 at `192.168.1.97:3232` using
`espota.py`; upload succeeded. Firmware reports build `Oct 6 2026 10:26:40`,
environment `grova_core_v1`, healthy/settings OK, synchronized time and Wi-Fi
connected after reboot. Rest remains enabled, the local run is idle, and
pump/light/both fans remain off. Existing Wi-Fi configuration was retained.
`/wifi` returns HTTP 200 with the setup form and no-store caching; `/api/v1/wifi`
reports connected, storage ready, no error and no running credential test.

Uploaded application SHA-256:
`851a506d123ff35c2fb793d3cafdc70e374fd5969be5187c903fc8de7f3908c8`.

This release also deploys the previously committed pump reservation and invalid
preset safeguards from `b1ad951`. The server dashboard was not deployed here.
No WLAN credentials were changed to force onboarding. Cube 002 currently detects
no OLED, so display/phone/AP onboarding acceptance awaits suitable hardware.
