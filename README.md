# GROVA Core

### Your environment. Your rules. Local control.

GROVA is an open-source controller project for growing spaces, greenhouses and
other environments where sensors and equipment need to work together. It brings
monitoring, lighting, ventilation and watering into one configurable system,
with control running directly on the device.

Set a schedule, respond to a sensor or operate equipment yourself. Start with a
single sensor and fan, then build a setup that fits your space.

[![Visit GROVA Home](docs/assets/visit-grova-home.svg)](https://grova.carrd.co/)

[Explore the features](#what-you-can-do-with-grova) ·
[Hardware](#built-around-real-hardware) ·
[Build the firmware](#build)

![GROVA Core prototype in its enclosure](docs/hardware/core-s3/photos/core-s3-enclosure.jpg)

*GROVA Core development prototype with its printed enclosure and accessible connections.*

## GROVA at a glance

| | What it means for your setup |
| --- | --- |
| **Monitor** | Read connected sensors and follow changes in temperature, humidity and other supported measurements. |
| **Automate** | Control compatible equipment manually, on a schedule or in response to a specific sensor. |
| **Stay local** | Use the controller's web interface on your phone or computer; automation runs on the controller without a cloud connection. |
| **Adapt** | Assign compatible devices to physical ports and choose their purpose, settings and control mode. |
| **Understand** | See measurements, warnings and rule diagnostics so you can follow why an action is requested or blocked. |
| **Own** | Inspect the source, keep control of your configuration and develop the system around your needs. |

## What you can do with GROVA

### Set up and try a system locally

Find sensors in the [sensor library](docs/sensor-library.md) and share a
personal template by QR code or file. Back up your full collection and
review duplicates before importing it in another browser. To
[replace a sensor](docs/sensor-replacement.md), check the affected rules,
compare readings and confirm the change in Pause. The
[system backup](docs/system-backup.md) gathers device assignments, sensor
profiles, templates, layouts and related settings into one local file.
[Review and undo changes](docs/configuration-review.md) before releasing
the outputs.
[Set up by goal](docs/goal-setup.md)
suggests suitable sources, dashboard cards and optional equipment. Test a
24-hour scenario in the browser, then review the assignment before saving.
Use the [block editor](docs/rule-blocks.md) for conditional responses and
the [daily report](docs/daily-report.md) for observed climate, tank changes
and estimated energy use. These guides are in German.

### Keep air moving when it is needed

Use fans for circulation, intake or exhaust. Run them at a chosen level, use daily
time windows or let a selected sensor determine demand. Supported variable outputs
allow percentage control, with configurable targets, limits and fallback behavior.

### Give lighting and equipment a routine

Create multiple daily operating windows or repeating intervals for compatible
equipment. Each device has its own control mode, so scheduled lighting can work
alongside sensor-driven ventilation and manually operated outputs.

### Plan controlled watering

Configure bounded pump or valve pulses with minimum pauses between runs. Persistent
execution records help prevent a pulse that already started from being repeated
after a restart. Actual water delivery still depends on the connected plumbing and
hardware; GROVA does not infer water flow from a command.

### See what your system is doing

Check current readings, recent measurement history and events in the local browser
interface. Rule diagnostics show the selected sensor, requested action and any
execution restrictions. Export events and back up device and rule settings for
later restoration.

On a Founder S3, open **System → System monitor** to see estimated load per
CPU core, chip temperature, RAM, PSRAM, firmware slot usage and response
times. From .593 the Core records up to 24 hours of samples in PSRAM
even with no browser connected. Download a report or compare readings across firmware updates in the
[system monitor](docs/system-monitor.md).

## A flexible foundation

GROVA is designed around **devices, sensors and rules**, rather than one fixed crop
or growing method. A propagation shelf, an indoor growing cabinet, a small greenhouse
or an environmental test setup can use the same basic approach:

**Connect a supported sensor → configure compatible equipment → choose how it should respond.**

The aim is practical automation that remains understandable as a setup grows:
fewer separate timers, less routine switching and one place to see how equipment
and environmental measurements relate.

### Connect a GROVA sensor

Open **Sensors → Which I²C sensors work?** to search the current Core's
driver list by chip, measurement or address. Try `VL53L0X` or `0x29`.
For a connected sensor, add its port or display name, e.g. `SHT41 port 3`.

With the Core powered off, plug a [supported sensor](docs/i2c-discovery.md#founder-esp32-s3)
into a free I²C port. Power up and open **Sensors**. Readings appear
automatically. Use a separate port for each sensor, including two of the
same model. Select **Add to dashboard** on an individual reading to keep
both readings in view. Existing automation rules keep their assigned ports.

At first start, **Set up all** pins the listed readings to the local
dashboard. **Customize** lets you pick individual readings. Reopen
**Sensors → Build your dashboard** at any time to choose room climate,
lighting or water tank readings. Search for `SHT41 port 3` to check
the live values, then choose **Select matches only**. **Undo pinning**
restores the previous layout while the confirmation is open. Try the
[three-sensor demo and bench worksheet](docs/sensor-commissioning.md)
without a connected Core.

Open **I²C ports** to jump to the right sensor. Use **Add name** to label
it in this browser. **Transfer sensor names and fill levels** lets you
copy names or distance settings to another browser on the same Core.
Review the mounting height and tank before accepting a calibration.

Choose **Set up** to see the suggested next step. On a combination
sensor, **Add all** puts the current readings on your dashboard. Select
one reading to check the last 15 minutes or start a rule. Choose the target,
review the response and save in Pause. For a downward-facing VL53L0X,
**Distance and fill level** turns two distances into a fill percentage.
You can set a low-level warning and estimate litres for a tank with
a constant cross-section. The [display and warnings](docs/i2c-discovery.md#set-up-a-reading)
stay in this browser and cannot stop a pump.

A third-party board with a supported chip and address follows the same
setup after checking voltage and pinout. For an MQTT gateway, open
**Sensors → Add sensor via MQTT**. Choose **Open sensor file** or enter
the ID and measurement yourself. Use **Convert units** to check a sample
from the gateway. Review the details and select **Add input**.
[Supported chips and external readings](docs/i2c-discovery.md#founder-esp32-s3)

On Founder .587 or later, open **Sensors → Add your own sensor** with
the outputs paused. Select **Scan I²C ports**, check the model and use
**Test reading** before saving. The Core keeps up to four additional
profiles across restarts. Choose BH1750, TMP102, MCP9808 or the LM75B
register preset from the library, or import a [sensor file](profiles/sensors/).
If several models share an address, check the chip label before testing.
Simple register
sensors can use **Create profile**. See the [German walkthrough](docs/sensor-profiles.md).

Protocols beyond those options may still need a [driver](docs/sensor-driver-kit.md).
The developer example and `python tools/new_sensor.py --wizard` produce
the same patch. Try sensor failure and recovery with the [virtual Core](docs/virtual-core.md).

## Built around real hardware

The current GROVA Core platform uses an **ESP32-S3**, with **16 MB flash** and
**8 MB PSRAM**. The board provides:

- **12 V and 5 V switched outputs** for compatible equipment.
- **Two PWM fan connections with tachometer inputs** for variable fan control.
- **Two 0–10 V outputs** for compatible controlled devices.
- **Eight multiplexed I²C channels** for sensor expansion.
- **Battery-backed RTC** for timekeeping across power interruptions.
- **USB-C and Wi-Fi**, plus connections for display, encoder and further expansion.

![GROVA Core ESP32-S3 PCB in its open enclosure](docs/hardware/core-s3/photos/core-s3-board.jpg)

*The controller PCB in its open enclosure. [View from above](docs/hardware/core-s3/photos/core-s3-top.jpg).*

[Pinout and hardware notes](docs/hardware/core-s3/README.md) ·
[Circuit schematic (PDF)](docs/hardware/core-s3/SCH_Schematic1_2026-11-01.pdf)

## Development status

GROVA is under active development. The current S3 firmware includes local Wi-Fi
setup, the browser interface, manual/scheduled/sensor-driven device control,
diagnostics, events, measurement history, backup/restore and OTA updates.
The OLED home screen shows the clock, operating state and climate readings.
Use the rotary encoder to pause or resume operation, adjust configured devices and change display settings.

Hardware validation is ongoing, including OLED alignment and encoder operation,
electrical output and load tests, sensor fault/recovery and long-term RTC operation.
Expansion connectors describe hardware possibilities. Driver support
and validation vary by interface. Multi-day growing programs and additional interface
integrations are future work.

Detailed release records and acceptance results live in
[software validation](docs/software-validation.md) and
[board bring-up](docs/board-bringup.md). The legacy V1 firmware remains a separate,
frozen reference target.

### 🧪 Founder Batch #01 (6 Test Units Available)

The first 10-piece hardware run is on the bench and running live validation. **6 spare Founder units** are currently available for builders who want to test GROVA Core in real setups (grow cabinets, terrariums, greenhouses) and share feedback.

* **What's included:** Assembled GROVA Core ESP32-S3 in its 3D-printed enclosure + an **SHT41** temp/humidity sensor, plus optional **VEML7700** (light) and **VL53L0X** (distance) sensors *(SCD40/SCD41 CO₂ sensors available upon explicit request)*.
  VL53L0X discovery and ranging have passed simulated tests. Verification
  on the actual Core and distance module is pending.
* **How to join:** Visit **[grovahome.com](https://grova.carrd.co/)** to sign up for updates or reach out directly via GitHub Discussions / Reddit (`u/dein-username`) with what you plan to automate.

## Development branches

| Branch | Purpose |
| --- | --- |
| `main` | Current GROVA Core ESP32-S3 development; default branch |
| `legacy/core-v1` | Frozen legacy ESP32 reference with its validated toolchain |

Hardware targets remain separate build environments. Historical release and freeze
tags retain their original names and commits.

## Build

Install PlatformIO Core and run from the repository root:

```sh
pio run -e grova_founder_s3
```

| Target | Purpose |
| --- | --- |
| `grova_founder_s3` | Current integrated ESP32-S3 application; default build |
| `grova_founder_s3_bringup` | Isolated S3 hardware diagnostic firmware |
| `grova_core_v1` | Frozen legacy ESP32 application |

See [firmware profiles](docs/firmware-profiles.md) for target details and
[Wi-Fi setup](docs/wifi-setup.md) for connecting the controller.

## Repository layout

| Path | Contents |
| --- | --- |
| `src/controller/` | Current S3 application, devices, automation and embedded web interface |
| `src/bringup/` | Isolated hardware diagnostic application |
| `src/modules/` | Shared services and legacy V1 modules |
| `include/boards/` | Hardware pin profiles |
| `docs/` | Firmware contracts, hardware references and validation records |
| `tests/controller/` | Hardware-free controller, policy and web tests |
| `tests/host/` | Shared/legacy lifecycle and Wi-Fi host tests, including common test adapters |
| `tests/embedded/` | PlatformIO board tests; hardware execution requires a prepared bench |
| `tools/` | Local web preview and first-flash packaging tools |

## Tests

```sh
python tests/controller/run_tests.py
python tests/host/run_tests.py
python tests/controller/check_web.py
```

Host tests require a C++17 compiler; web syntax checks require Node.js. Controller
tests also use the ArduinoJson headers installed by the S3 build. For Zig, pass
`--compiler /path/to/zig --zig`. Browser acceptance scripts and the embedded test
procedure are explained in [tests/README.md](tests/README.md).

CI compiles all three firmware targets, compiles the embedded pump tests without
uploading or executing them, runs the host suites, checks embedded JavaScript and runs the mocked browser suites.
Automated checks complement physical acceptance; they do not establish water flow,
electrical levels or correct load behavior.

## Documentation

- [Documentation index](docs/README.md)
- [OLED menu and encoder guide](docs/display-ui.md)
- [Architecture](docs/architecture.md) and [API](docs/api.md)
- [Hardware and bring-up](docs/board-bringup.md)
- [Software validation](docs/software-validation.md)
- [Legacy V1 freeze](docs/v1-freeze.md)
- [Contributing](CONTRIBUTING.md)
- [License](LICENSE) and [change log](CHANGELOG.md)
