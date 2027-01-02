# GROVA module EEPROM v1

The [codec](../src/controller/module_eeprom.h) and host fixtures use the
same R02 format as the earlier sensor branch. The [Soil reader](../src/controller/soil_memory.h)
checks both main memory slots independently and reads the ID page again
before publishing. [Climate diagnostics](../src/controller/climate_memory.h)
only check the ID page and the first page of each slot. The target is
M24C32-DFMN6TP with E2 high and E1 and E0 low. Use one module per isolated
TCA9548A channel. A conflict on the upstream bus prevents access.

**Founder .596 only reads the sensor memory.** No EEPROM payload, lock
instruction or lock-status query is issued. Personal profiles belong to
the [browser](soil-calibration.md). The firmware build excludes the host
encoder. An empty ID page cannot identify the module uniquely.

## Physical layout and acquisition

The [ST M24C32-DF datasheet, sections 5.1 and 5.2](https://www.st.com/resource/en/datasheet/m24c32-df.pdf#page=10)
describes random reads, page writes and the internal programming cycle.
The device holds 4,096 bytes with 32-byte pages. Slot A occupies
`0x0000–0x07FF`, slot B `0x0800–0x0FFF`. Each can contain one calibration record.

Random reads send the two-byte memory address high byte first, then a
repeated START and a read. No EEPROM payload follows the address. Read the
first page of each slot, call `slotReadSize` and fetch only the remaining
declared bytes in chunks of at most 32. The result includes the header.
A slot requires 1 to 64 reads. Decoding never uses bytes beyond its
declared length. A short read is a transport failure. Discard that attempt
and do not reuse bytes from another port or a previous attempt.

## DF identification page

The DF has 32 additional bytes outside the 4,096-byte main array.
With E2:E1:E0 set to `100`, use `0x5C` with the word address `0x0000`
(A10 clear) and read exactly 32 bytes from offset zero. See
[ST DS0952 Rev. 33, tables 2–4](https://www.st.com/resource/en/datasheet/m24c32-df.pdf#page=9).
The firmware issues no lock or lock-status commands. A readable page
does not establish its lock state.

| Offset | Bytes | Little-endian GROVA ID v1 |
| --- | --- | --- |
| 0 | 4 | ASCII `GVID` |
| 4 | 1 | Version `1` |
| 5 | 1 | Module type from the catalogue below |
| 6 | 2 | Hardware revision, `2` for R02. Zero and `0xFFFF` are reserved |
| 8 | 8 | Immutable GROVA board serial. Zero and all ones are reserved |
| 16 | 1 | Manufacturer chip serial length in bytes. Zero when absent, 4 for SHT4x or 6 for SCD4x |
| 17 | 6 | Unsigned manufacturer chip serial, unused bytes zero |
| 23 | 5 | Reserved, zero |
| 28 | 4 | CRC-32/ISO-HDLC over bytes 0–27 |

Only 32 bytes of `FF` count as blank. Missing data, short reads, a
non-GROVA header, unsupported format, reserved values or a failed CRC
yield no usable identity. GROVA assigns the board serial independently
of any chip serial. Do not assume a factory serial number on the EEPROM.

DF calibration requires a valid ID page and a selected valid slot on
the same channel. Each slot references the CRC of its ID page. A missing,
invalid or different ID blocks calibration. The reader combines identity
and calibration in RAM only after checking the reference. Updating a
profile never changes the ID page.

## Calibration record layout

All multibyte **record** fields use little-endian order. No ABI padding
or C++ struct image is stored. Bytes beyond the declared length are ignored.

| Offset | Bytes | Value |
| --- | --- | --- |
| 0 | 4 | ASCII `GVCL` |
| 4 | 1 | Format version, currently `1` |
| 5 | 1 | Reserved flags, zero |
| 6 | 2 | Total bytes used, from 32 to 2,048 inclusive |
| 8 | 4 | Binding reference copied from bytes 28–31 of the checked ID page |
| 12 | 4 | Generation, incremented on every committed change, modulo 2³² |
| 16 | 8 | Reserved, zero |
| 24 | 4 | CRC-32/ISO-HDLC over bytes 0–23 followed by bytes 32 through length − 1 |
| 28 | 4 | Commit marker, exactly ASCII `DONE` |
| 32 | variable | Sequence of typed fields, optionally empty |

CRC-32 uses reflected polynomial `0xEDB88320`, initial and final XOR
`0xFFFFFFFF`. The check value for ASCII `123456789` is `0xCBF43926`.
It detects accidental corruption. A 32-bit reference can collide and
cannot establish authenticity. Check physical identity independently.
The signature, format byte and marker positions form the stable envelope
for future readers. An unrecognised committed version blocks older copies.

### Sensor information and calibration by module type

| Type | Board | Chip serial on ID page | Soil profile in main memory |
| --- | --- | --- | --- |
| 1 | Soil | Absent | Optional |
| 2 | Climate | Optional, 4 bytes | Absent |
| 3 | CO₂ | Optional, 6 bytes | Absent |
| 4 | Spectrum | Reserved for extension | Absent |
| 5 | Light | Reserved for extension | Absent |
| 6 | Distance | Reserved for extension | Absent |
| 7 | Air quality | Reserved for extension | Absent |

The type catalogue reserves identities for future modules. Each driver
still needs independent chip identification, compatible hardware and
measurement validation. For Climate compare a recorded serial against
the SHT4x serial read on the same port. The TI part and manufacturer
registers identify a model shared by every Soil probe.

At later provisioning, allocate the board serial once in a controlled
local lot register and check uniqueness across all lots. Preserve leading
zeros using 16 hexadecimal digits when interchanging the 64-bit number.
An empty EEPROM provides no unique board serial. A duplicate detected
on the controller requires investigation. Keep board identity and calibration outside the controller's
settings backup and portable profiles.

### Calibration fields

Each field starts with a two-byte tag and a two-byte **value** length,
then exactly that many bytes. There is no padding or terminator. Tag zero
is invalid. The high bit requires the reader to understand the field.
Unknown required tags block interpretation. Other unknown tags are
skipped. When updating an image, pass the complete previous record to the
host encoder to copy these optional fields byte for byte in their original
relative order, after the known fields. It rejects insufficient space,
overlapping buffers, invalid source records and changed identities.

Each slot contains a complete set of zero to four Soil profiles. A Soil ID
is required for either of the following tags.

| Tag | Occurrences | Meaning |
| --- | --- | --- |
| `0x8002` | Zero or one | First profile. If there is a factory profile, it must be here |
| `0x8003` | Zero to three | Additional user profiles, only after the first profile |

Revisions must be nonzero and unique across this set, including the
factory profile. They identify the calibration independently of a
potentially repeated substrate label. Profile order does not select a
calibration. A record without profiles carries no active calibration.
Both tags use the following offsets relative to their field value.

| Offset | Bytes | Value |
| --- | --- | --- |
| 0 | 1 | Method `1`, relative two-point substrate moisture |
| 1 | 1 | Active zone mask, bits 0 through 3 for Z01 bottom through Z04 top. At least one set, upper bits clear |
| 2 | 1 | Profile origin. `0` for an ordinary profile, `1` for an explicitly designated factory calibration |
| 3 | 1 | Reserved, zero |
| 4 | 4 | Nonzero profile revision |
| 8 | 4 | One CAPDAC code per zone, 0 through 31 |
| 12 | 32 | Four pairs in Z01–Z04 order, dry then wet, each IEEE-754 binary32 in pF |
| 44 | 1–32 | UTF-8 substrate label occupying all remaining bytes. No NUL, C0/C1 controls, DEL or all-space label |

The firmware checks all fields and the active zone mask. A valid
factory profile takes priority. A single valid non-factory profile can
also be used. Several non-factory profiles without an unambiguous default
produce the diagnostic state `multiple`. A factory bit establishes declared
origin only. It cannot prove that the profile suits the current substrate.

## Selecting a record

Both slots are complete alternatives. The newer valid generation wins,
including unsigned rollover. Equal generations with different checksums
and a difference of exactly half the generation range are ambiguous.
An incomplete or CRC-damaged copy can leave its valid peer usable. An
unknown committed version, identity conflict or failed transport blocks
interpretation. An all-FF slot header describes only that header.

Soil percentages are relative to the two references per covered zone.
Each pair must be finite, distinct and strictly within the range of
±15 pF around its CAPDAC offset of 3.125 pF per code. The dashboard checks
the live CAPDAC before using these values. See [status fields](api.md#soil-status).
