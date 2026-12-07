# SENSITIZER

**Sensor-based automated liquid dispenser with IoT monitoring and persistent event logging.**

This academic project combines an Arduino Pro Mini, an ESP-01 (ESP8266) gateway and a PHP/MySQL-compatible web backend. It uses actual distance and weight measurements rather than simulated readings. This repository contains the Complete release finalized on 7 December 2026.

## Features

- Automatic hand detection using a VL53L0X time-of-flight sensor.
- Liquid weight monitoring using a NAU7802 load-cell interface and spill detection.
- Automatic and authenticated website-triggered dispensing with safety checks.
- AUTO, MAINTENANCE and SLEEP modes with RGB status indication.
- AVR power-down sleep, ESP-assisted wake and sensor standby.
- EEPROM event journal and persistent ESP LittleFS queue for offline operation and replay.
- HTTPS device communication, authenticated browser commands, event history and CSV export.
- Software test programs for controller logic and persistent storage.

## System overview

```mermaid
flowchart LR
    S[Distance, weight and spill sensors] --> M[Arduino Pro Mini]
    M --> P[Pump and status outputs]
    M <--> E[ESP-01 gateway / LittleFS]
    E <-->|HTTPS| A[PHP API]
    A <--> D[(MariaDB / MySQL)]
    A <--> W[Web dashboard]
```

## Operating modes

| Mode | LED | Operation |
| --- | --- | --- |
| AUTO | Green | Hand-triggered or checked remote dispensing |
| MAINTENANCE | Blue | Automatic dispensing disabled; checked manual dispense and buzzer test |
| SLEEP | Red | Pump off; AVR sleeps while ESP remains reachable for wake |

## Repository layout

| Path | Contents |
| --- | --- |
| `ProMiniComplete/` | Controller sketch, configuration, control logic, journal and bundled sensor drivers |
| `EspComplete/` | Gateway sketch, storage queue, public TLS roots and credential template |
| `InitializeStorage/` | Explicit LittleFS initialization sketch |
| `server/` | Dashboard, API and incremental database schema |
| `tests/` | Host-only software tests and stubs |
| `install-server.cmd` | Windows installer for an existing deployment |
| `START_HERE.md` | Detailed hardware, firmware, deployment and troubleshooting instructions |
| `VALIDATION.md` | Original software validation report and limitations |

## Requirements

- ArduinoJson **6.21.5**, installed via Arduino IDE Library Manager for the ESP firmware.
- Arduino IDE with Arduino AVR Boards 1.8.6 and ESP8266 board package 3.1.2 (versions used in original validation).
- Arduino Pro Mini ATmega328P, 5 V / 16 MHz; ESP-01 with compatible flash layout.
- VL53L0X, NAU7802/load cell, spill sensor, pump driver and RGB LED; appropriate regulated power and interface wiring.
- Existing PHP web application with authentication, configuration helpers and an application database account; MariaDB/MySQL and working HTTPS.

## Getting started

1. Download or clone the repository. Keep each Arduino sketch in its matching folder, including the bundled `ProMiniComplete/src/` sensor libraries. Install ArduinoJson 6.21.5 via Library Manager before compiling the ESP sketch.
2. Review `ProMiniComplete/Config.h` and the wiring instructions in [START_HERE.md](START_HERE.md). Direct I2C uses A4 (SDA) and A5 (SCL); the expected addresses are 0x29 and 0x2A. RGB is D5/D6/D7, common cathode. Keep pump power disconnected during initial checks.
3. Open `ProMiniComplete/ProMiniComplete.ino`, select Arduino Pro or Pro Mini (ATmega328P, 5 V, 16 MHz), compile and upload.
4. Verify the ESP flash capacity and layout. The original build used Generic ESP8266 Module, 1 MB flash and 256 KB filesystem. Use `InitializeStorage` only for deliberate initialization; formatting erases stored records.
5. Set up the existing server using the instructions below. Copy `EspComplete/Secrets.example.h` to `EspComplete/Secrets.h`, and privately fill in Wi-Fi credentials and the matching device key. Keep `EVENT_EPOCH` unchanged unless deliberately migrating the MCU EEPROM identity.
6. Open and upload `EspComplete/EspComplete.ino`. Confirm real sensor readings, storage health, mode changes and safe pump operation using the supervised checks in [START_HERE.md](START_HERE.md).

## Server deployment

**This is an update package, not a standalone web server installation.** The original base application (`config.php`, login helpers, private secrets and database account) is not included. The supplied SQL adds four `complete_*` tables to an existing `sensitizer` database; it does not create the entire original database or migrate historical data.

1. Back up your existing website and database.
2. Review the paths and service account in `install-server.cmd`. See [server/CONFIGURATION.md](server/CONFIGURATION.md) for required dependencies.
3. Import `server/complete_schema.sql` as a database administrator after confirming the existing database and application account.
4. Run the installer as Administrator on the intended Windows deployment. It copies the dashboard/API and creates a device key if absent. It does not replace existing base configuration files.
5. Copy the matching device key into the local ESP secret header, then verify HTTPS and authenticated dashboard access. Review the rollback instructions in `START_HERE.md` before deployment.

## Testing and limitations

The original validation report records successful firmware builds, host assertions and syntax checks. The ESP firmware now uses an externally installed ArduinoJson 6.21.5 rather than a bundled copy; this revised build has not been recompiled. Physical sensor measurements, pump dose, current consumption, live database integration and end-to-end device command handling were not verified in that report. Host stubs are software tests, not hardware evidence. Offline storage is finite; no fixed retention duration or whole-device microamp consumption is claimed.

See [VALIDATION.md](VALIDATION.md) for details. Hardware design files are intentionally excluded.

## Security

Real Wi-Fi credentials and device API keys are not included. Copy the example configuration locally and never commit the populated file. Keep private server files and tokens outside the web root and repository. If credentials have been shared or committed previously, rotate them. The TLS trust anchors included here are public CA certificates, not private keys.

## Third-party dependencies

Bundled Pololu VL53L0X 1.3.1 and SparkFun NAU7802 1.0.6 retain their original license files. ArduinoJson 6.21.5 is an external dependency (MIT license), installed through Library Manager; see https://arduinojson.org/. No new license is assigned to the project itself.
