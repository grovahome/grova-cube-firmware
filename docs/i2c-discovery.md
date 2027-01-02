# I2C Discovery

## Founder ESP32-S3

**Sensors → Which I²C sensors work?** searches the drivers installed on
the connected Core. Try `SHT41 0x44`, `distance` or `0x76`. For connected
devices you can also search by display name and port. For example,
`North port 3` finds a sensor named North on port 3. All terms must
match the same sensor. Each match
lists the measurements supported by that driver. An identified sensor
also has a button showing its port, address and status. Select it to
open that sensor. Several chips can share an address. The link requires
the model and port to match as well, so a BMP280 cannot be mistaken
for a BME280 on the same address.

With the Core **powered off**, plug each supported GROVA sensor into
its own free I²C port. Power up and open **Sensors**. The Core starts
measuring automatically. There is no address, driver or pairing step.
Live electrical hot-plugging is still unverified.

| GROVA sensor | Founder driver | Readings |
| --- | --- | --- |
| Climate | SHT4x, including SHT41, or AHT20 | Temperature and humidity |
| Soil R02 | FDC1004 with both EEPROM addresses | Four capacitances in pF and, with matching references, relative substrate moisture |
| CO₂ | SCD41 | CO₂, temperature and humidity |
| Pressure | BME280 | Pressure, temperature and humidity |
| Pressure | BMP280 | Pressure and temperature |
| Light | VEML7700 | Illuminance in lux |
| UV | LTR390 | UV index |
| Distance | VL53L0X | Distance in mm |

**Soil** appears on the overview and in the sensor list. Read the zones
from Z04 at the top to Z01 at the tip. A dash means there is no usable
measurement. The [raw readings](api.md#soil-status) cannot control watering.
The [.595 bench test](software-validation.md#founder-595-sensors) verified
four live channels on one board. From .596, the Core checks the ID page
and calibration slots automatically. Choose **Calibrate now** or
**Edit calibration** on either Soil card for [custom references](soil-calibration.md).

For **VL53L0X**, use one sensor per port at its default address
`0x29`. The Core checks the chip ID, calibrates the sensor and reports
**Distance**. A missing target or a rejected range leaves the value
unavailable. The firmware accepts 30–2000 mm with good device status.
This filter does not guarantee that range on a particular surface or in
bright light. Optical performance and board timing still need bench tests.
For **Out of range**, move the target inside that interval. For **No
reliable distance**, check the sensor's view of the surface. The Core
tries again automatically.

The sensor count in the navigation shows identified sources, including
those waiting for their first reading. When the dashboard sees a change,
select the notice to go to the sensor. For two sensors measuring the
same quantity, the overview shows which port supplies the reading.
Open **Main readings** on a card to select the source for each overview
reading. The choice applies to this browser and Core. Rules remain unchanged.
To compare readings, open **Settings** on the other sensor's card
and use **Add to dashboard** next to its reading.
If a pinned reading is also the automatic choice, one card shows that
source and measurement. The first position and either width request
apply. Both choices remain in **Edit view**. If the automatic source
changes, both cards appear. **Create virtual sensor** combines existing
measurements.

Open **I²C ports** and select the sensor on one of the eight ports to
see its measurements. Each identified source has its own entry, even
when two sensors share a port. **No sensor detected** means the Core has
no recognized sensor there. An unsupported module could still be attached.
The system bus has separate sensor cards outside this port map.

For physical sources, open **Settings** on the sensor card first.
Select **Add name** to give a sensor a display name of up to 32 characters.
Choose **Rename** and save an empty field to reset it. This browser stores
names separately for each Core. A physical name follows the chip model and
port, so replacing a module with the same model there keeps the name. An
MQTT name follows the input ID and measurement. Renaming leaves source IDs,
rules and controller backups unchanged.

To copy local names, open **Transfer sensor names and fill levels** and
choose **Save names to file**.
In the other browser on the same Core, choose **Review file** and then
**Apply selection**. Check a box to replace an existing name. The file
includes only named, ready physical sensors with no pending replacement
and named, configured MQTT inputs on unpaired Cores. Unavailable sources
are skipped. The browser reads the file locally and leaves the Core's
settings untouched.

Choose **Save fill levels to file** to transfer distance settings separately.
Only sources with fresh distance readings can take part. Open **Review
file** in the other browser. Compare the source, empty and full distances,
warning limits and usable volume. Verify the mounting height and tank shape
before selecting each entry and choosing **Apply selection**. All entries
start unchecked. A changed source, expired reading or local edit during
review requires a new review. Neither file changes the Core or its rules.

If a sensor disappears, the Core retries automatically. Check the cable
with power off and reconnect it at the **same port**. Moving it to a
different port creates a different source. Rules retain their bindings.
If **Readings blocked** appears, choose **Use new sensor** on the banner
or **Review sensor assignment** on the sensor card. Check the serial
numbers and affected rules, then confirm in Pause.
The [replacement check](api.md#sensor-replacement) protects rules when
the Core detects a different SHT4x or SCD4x serial at that location.

### Set up several sensors

With two to four ready sensors on an unused Core, the overview lists the
readings and ports. **Set up all** pins the listed readings in one step.
Use **Customize** to choose individual measurements. Larger inventories
and previously hidden readings go through review. When a sensor is still
waiting for data, open **Sensors → Build your dashboard** to start with
the available readings. You can reopen this dialog later.

Select **Room climate**, **Lighting**, **Water tank** or **All readings**.
The presets select available physical readings by quantity. Clear a box to
omit a reading from the proposal. Existing cards and source bindings are
kept. **Move selected cards to the top** gives these readings priority
while preserving the relative order of other cards. The dialog explains
when it will show a previously hidden live readings section. Select
**Apply selection**. For a distance sensor, the confirmation includes
a shortcut to the separate calibration dialog.

Selections apply to this browser and Core. They never set a target, assign
an output or start a pump. A changed inventory, an expired measurement or
a reboot requires a fresh review. A changed layout in another tab requires
a reload. For backup sources and reference measurements, expand **Advanced
sensor tools**. Links from replacement and backup checks open it directly.

If a missing sensor matches the model and address of one on another port,
check the cabling with power off. This hint cannot establish that it is
the same device. Rules retain the original port.

### Set up a reading

Select **Set up** on the detection notice or sensor card. The assistant
shows the model, port and reading, then highlights a useful next step.
For a combination sensor it starts with the first available measurement.
Choose another from the list at any time. The selection stays on that
source and quantity even if the reading expires or the device order
changes. Detection alone never changes the layout, assigns a device or
sends a command. A reboot or pending replacement requires checking the
source again. Local names update across tabs. If two edits overlap, the
browser asks before replacing the other tab's name.

- **Add to dashboard** keeps this particular reading visible. For a
  combination sensor, **Add all** adds the current readings from this
  sensor in one step. The number on the button counts live measurements.
  Existing cards are kept. These changes apply to this browser.
- For a VL53L0X the assistant first highlights **Distance and fill level**.
  After calibration it shows the level and any warning next to the
  reading. A rejected measurement shows guidance for checking the target
  or the sensor's view.
- **Check readings** looks at the last 15 minutes. A spike needs five
  consecutive valid samples. A constant value hint needs all 30 readings
  and 26 consecutive checks. A stable environment can give the same result.
  The check leaves the measurements and the output settings unchanged.
- **Draft rule** opens the device editor with the source selected. Set
  a target, check the direction, limits and fallback, then review and
  save in Pause. Changing the measurement clears previous targets, limits,
  limit actions and curve inputs. Check the new band and hysteresis.
  If a manual or scheduled device has inactive rules, choose whether to
  keep them or use only the new sensor. Check any missing readings and
  the fallback shown in the review. Using only the new sensor resets the
  fallback to off and keeps pulse and cooldown settings. Cancelling
  leaves the saved configuration unchanged. When all six rules are in use
  or a condition is attached, the assistant can only replace the inactive
  set, including its condition. Edit the device directly to keep those rules.
- **Check backup source** appears for two live local sources of the same
  measurement. Check the proposed order and maximum difference. Requiring
  one valid source permits failover. Requiring two blocks operation on a
  single reading. Run the check, then select the tested **Source policy**
  in a matching rule and save it. A saved browser preview alone has no
  effect on the controller.

For **Distance and fill level**, aim the sensor down at the surface.
Measure the empty and full distances in millimetres or capture each from
a fresh reading. Empty must be farther away. With 800 mm empty and 200 mm
full, 500 mm means 50% of the calibrated **height**. The minimum
distance warning is useful near the top of a tank.

Open **Tank shape, litres and alert** to set a low-level alert and
enter the usable volume. For a box or upright cylinder with the distances
above, 650 mm corresponds to 25% of the height and 5 L in a 20 L tank.
For a **horizontal cylinder**, calibrate across the full inside diameter.
The same reading corresponds to about 19.55% of the volume and 3.91 L.
This shape uses volume percentage for the alert. For an irregular or
tapered tank, leave the shape at its default and litres blank to track
height alone.

Open **History → GROVA daily report** for estimated daily draw,
refills and unusual level changes. The dashboard records fresh samples
every five minutes while visible. The forecast needs at least six hours
of measurements. [Calculation and limits in German](daily-report.md).

Outside the two endpoints you see a range warning. Stale samples lose
their level display. These settings stay in this browser for this Core
and exact source. They cannot stop a pump. Provide independent overflow
and dry-run protection.

For a serial-number change on a supported sensor, **Review sensor assignment**
shows the identities and affected assignments. Verify the replacement,
confirm in Pause and check its calibration before resuming.

### Add a third-party sensor

**Same chip and address as a supported sensor** · Check the module's
voltage, pinout and I²C address. If compatible, connect it as above.
The [catalogue](../src/controller/sensor_catalog.h) matches chips
independently of the board manufacturer.

**Additional I²C profile** · With outputs paused on Founder .587, choose
**Sensors → Add your own sensor → Scan I²C ports**. Check the suggested
model and take a trial reading. Save a compatible profile directly on
the Core. The three library protocols and the simple register reader
are described in the [profile guide](sensor-profiles.md).

**Sensor on an MQTT gateway** · Connect the Core and gateway to the same
broker and set both clocks. On the regular or signed Founder profile,

1. Open **Sensors → Add sensor via MQTT**.
2. Choose **Open sensor file** for the gateway's [JSON description](api.md#discover-and-bind-an-external-sensor-node)
   or enter an ID such as `room1` and select the measurement.
3. Use **Convert units** if needed, then check the details and select **Add input**.
4. Use the displayed topic and JSON format at the gateway. Send each
   reading with its own measurement time and Retain off.

The reading appears under **Sensors**. Choose **Add to dashboard** to
keep it in view. The source `mqtt/room1` is available for rules and history.
Each card shows what depends on that reading. If data stops arriving,
check the connection and clock hints on the card. Open **Topic and example**
to compare the gateway's topic, unit and payload with the expected format.
Replace the example timestamp with the actual measurement time. The
reported age is an upper bound at the last status update. The unit
preview shows how to configure the [Python adapter](api.md#discover-and-bind-an-external-sensor-node).
The gateway must send the unit shown for the input.

Up to four inputs can carry temperature, humidity, pressure, CO₂,
illuminance, UV index or distance. The paired HTTPS lab profile disables
external inputs.
[Gateway format and limits](api.md#external-mqtt-sensor-inputs)

**New I²C protocol** · The Core needs a matching driver to read the
chip. An address alone cannot identify its data format. For a single
reading with a fixed conversion time, run `python tools/new_sensor.py --wizard`
to check the proposal offline. See the [driver kit](sensor-driver-kit.md)
or the [driver architecture](architecture.md#adding-a-founder-sensor).

## Legacy PCB v1

The following address list, status fields and priority notes describe
the older PCB v1 firmware.

The firmware scans the configured I2C bus and reports known GROVA sensor and
system module addresses through HTTP status, MQTT telemetry, and the local ESP
status page.

No I2C sensor is required. If a known module is present, it is reported as
present and its reader is initialized automatically when that reader is part of
the active firmware. If it is missing, the cube keeps running and the matching
telemetry channel remains `null`.

### Current Known I2C Modules

| GROVA module | Device | Address | Data |
| --- | --- | --- | --- |
| GROVA Climate | SHT41/SHT4x | `0x44`, `0x45` | Temperature, humidity |
| GROVA PCB v1 Climate | AHT20/AHTx0 | `0x38` | Temperature, humidity |
| GROVA Light | VEML7700 | `0x10` | Ambient light / lux |
| GROVA CO2 | SCD41 | `0x62` | CO2, temperature, humidity |
| GROVA Pressure | BME/BMP | `0x76`, `0x77` | Pressure, temperature, optional humidity |
| GROVA UV | LTR390 | `0x53` | UV index, ambient light |
| System Display | SSD1306 OLED | `0x3C`, `0x3D` | Local display |
| System RTC | DS3231/DS1307 | `0x68` | Offline time source |

### Status Shape

`GET /api/v1/status` and MQTT telemetry include:

```json
{
  "i2c": {
    "sda": 21,
    "scl": 22,
    "found_count": 2,
    "devices": [
      {
        "id": "sht4x_44",
        "name": "SHT41/SHT4x",
        "module": "GROVA Climate",
        "addr": "0x44",
        "present": true
      }
    ]
  }
}
```

Telemetry also includes a stable `environment` object. Channels without a
connected/implemented sensor are emitted as `null` so MQTT consumers and future
apps can keep one fixed schema:

```json
{
  "environment": {
    "temperature_c": 23.4,
    "humidity_pct": 58.2,
    "pressure_hpa": null,
    "co2_ppm": null,
    "lux": null,
    "uv_index": null,
    "temperature_source": "SHT41",
    "humidity_source": "SHT41",
    "pressure_source": "NONE",
    "co2_source": "NONE",
    "lux_source": "NONE",
    "uv_source": "NONE"
  }
}
```

### Sensor Priority

Temperature and humidity should prefer the best available source, not a required
one:

1. SHT41/SHT4x
2. AHT20/AHTx0
3. SCD41
4. BME280, when present and humidity is available

In the current PCB v1 firmware line the SHT41/SHT4x and AHT20/AHTx0 drivers are
compiled in by default. If a supported climate sensor is connected and
initializes successfully, it becomes the active temperature/humidity source
according to the priority above. If it is not connected, the cube continues with
the next available source.

BME/BMP pressure, VEML7700 lux, SCD41 CO2, and LTR390 UV readings are
independent optional data channels. Missing channels must not create firmware
errors unless a future user-selected automation explicitly depends on them.

The firmware is designed for boot/restart autodiscovery and periodic best-effort
rescans. Fully supported live hot-swap under load is not guaranteed yet.

## Future GROVA Boards

The current implementation detects known device addresses. Future
self-developed GROVA sensor boards should add a board identity layer, for
example with an onboard EEPROM or equivalent ID mechanism, so the firmware can
identify module type, revision, serial number, calibration data, and preferred
address without relying only on a raw I2C address.
