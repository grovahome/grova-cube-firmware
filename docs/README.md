# Firmware documentation

## Current ESP32-S3 controller

- [Master roadmap, repository audit and feature matrix](MASTER_ROADMAP.md)
- [Confirmed Founder architecture decisions, 18 December 2026 (German)](founder-decisions.md)
- [Portable application profile format draft](PROFILE_FORMAT.md)

- [Architecture and build separation](architecture.md)
- [OLED menu and encoder guide](display-ui.md)
- [Equipment and port assignment](equipment.md), [review and undo](configuration-review.md)
- [Sensor library](sensor-library.md), [custom profiles](sensor-profiles.md) and [replacement](sensor-replacement.md)
- [System backup and restore](system-backup.md) and [system monitor](system-monitor.md)
- [Virtual climate readings and source selection](virtual-sensors.md)
- [Automation rules](automation.md) and [scheduling](scheduling.md)
- [Event log](event-log.md), [history and backup](history-backup.md)
- [Board bring-up and physical acceptance record](board-bringup.md)
- [Software validation](software-validation.md)
- [S3 schematic and pinout](hardware/core-s3/README.md)

## Shared services and reference

- [API](api.md), [command safety](command-safety.md), [Wi-Fi setup](wifi-setup.md)
- [Firmware profiles](firmware-profiles.md), [I2C discovery](i2c-discovery.md)
- [Fan control](fan-control-concept.md), [pump safety](pump-safety.md)
- [Local run lifecycle](local-run-lifecycle.md)
- [Legacy setup](setup.md), [technical reference](technical.md), [V1 freeze](v1-freeze.md)
- [Repository conventions](repository-conventions.md) and [test guide](../tests/README.md)

Older dated sections are historical evidence. Consult the latest validation and
bring-up records before treating an older limitation or acceptance result as current.
