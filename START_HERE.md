# Sensitizer Complete — actual sensors

Final configuration confirmed 7 December 2026: RGB red=D5, green=D6, blue=D7, common cathode to GND. HIGH turns a channel on. D5/D6 support PWM; D7 uses digital on/off.

This package uses real VL53L0X distance and NAU7802 weight readings. The TCA9548A is bypassed: A4 is SDA and A5 is SCL. The pump can run from automatic hand detection or an authenticated website command. It does not invent readings or subtract a preset dose from the tank weight.

## Files

- ProMiniComplete: ATmega328P 5 V / 16 MHz firmware, sensor drivers, EEPROM event journal and USB debugging.
- EspComplete: ESP-01 firmware, verified HTTPS, persistent LittleFS event queue and command transport.
- InitializeStorage: separate, deliberate filesystem initialization utility.
- server: main dashboard, API and SQL schema; uses your existing login/configuration.
- install-server.cmd: installer for the existing Windows server paths.
- tests: host-only verification programs; do not upload these to the boards.

## Arduino setup

1. Extract the whole folder. Keep each .ino in its matching folder and preserve ProMiniComplete/src.
2. Install Arduino AVR Boards 1.8.6 and ESP8266 board package 3.1.2 through Boards Manager. The Pro Mini sensor libraries are bundled. In Arduino IDE, open Library Manager, search for ArduinoJson by Benoit Blanchon, select version 6.21.5 and click Install before compiling the ESP sketch.
3. Check ProMiniComplete/Config.h against the physical wiring before upload. The RGB configuration is D5/D6/D7, common cathode (active HIGH). Each LED channel needs an appropriate current-limiting resistor.
4. Select Arduino Pro or Pro Mini, ATmega328P (5 V, 16 MHz), and the correct port. Compile ProMiniComplete.ino. Keep the pump electrically disconnected for initial checks.
5. Confirm direct I2C wiring, sensor supply voltage and power-enable polarity. Do not rely on firmware to resolve a clamped SDA/SCL line. The expected addresses are 0x29 and 0x2A.
6. For ESP-01 select Generic ESP8266 Module and the flash layout matching its actual chip. Tested compilation uses 1 MB flash with 256 KB filesystem; verify your module before choosing this layout. Keep the layout unchanged on subsequent uploads to preserve logs.
7. If the filesystem is new and uninitialized, upload InitializeStorage, open Serial Monitor at 115200, and check the reported physical flash capacity. Type FORMAT only if erasing the filesystem is intended. This deletes existing stored data. Normal firmware never auto-formats a failed filesystem.
8. Complete the server setup below, copy EspComplete/Secrets.example.h to EspComplete/Secrets.h, then enter Wi-Fi credentials and the new device key, then upload EspComplete.ino. Keep secrets private. EVENT_EPOCH changes only after intentionally clearing/replacing the MCU EEPROM, to avoid reusing event identities.

## Server setup

1. Back up the existing website and database before migration. This package depends on the existing config.php, login helpers, private secrets and application database account; it is not a fresh standalone server installation.
2. Review install-server.cmd paths. Defaults are C:\xampp\sensitizer-local, C:\xampp\sensitizer-private, and C:\SensitizerServer\php\php.exe. The service account is NT SERVICE\SensitizerApacheV2.
3. Import server/complete_schema.sql as a database administrator into the existing sensitizer database. It adds complete_* tables and grants the existing application account access. It does not migrate old test history into the new event tables.
4. Run install-server.cmd as Administrator. It preserves the old index in the private folder, replaces the main dashboard, and creates complete-device-key.txt if absent.
5. Copy that key privately into the ESP Secrets.h API_KEY. The API URL defaults to https://sensitizer.tech/api/complete.php?device=1. Existing TLS, DNS and server configuration must remain operational.
6. Log into the main dashboard. Confirm fresh MCU readings, filesystem health and device state before enabling the pump.
7. To roll back the dashboard, restore index-before-complete.php.bak from the private folder to the web root as index.php. Keep firmware/API versions matched; restoring only the dashboard does not restore old firmware behavior.

## Modes and outputs

| Mode | LED | Behavior |
|---|---|---|
| AUTO | Green | Hand detection or checked website command can dispense |
| MAINTENANCE | Blue | Automatic dispense disabled; checked manual dispense and buzzer test available |
| SLEEP | Red | Pump off, MCU power-down; ESP remains reachable for wake |

The firmware currently uses steady digital LED levels, including on PWM-capable pins. This keeps colors distinct while the AVR timers are stopped in sleep. PWM brightness fading is not implemented. Full RGB mixing is possible, but these three modes use single channels.

Low-power behavior: AVR power-down, BOD disabled during sleep, ADC off, NAU software standby, ToF idle, spill supply off. The ESP remains powered for network commands and the mode LED remains on. Sensor supply rails remain on by default to avoid I2C backfeeding through fixed pull-ups. CUT_SENSOR_POWER_IN_SLEEP may be enabled only after confirming suitable switched pull-up wiring. This is not a claim that the entire device has microamp sleep consumption.

## Initial physical checks

1. Leave pump power disconnected. Open Pro Mini Serial Monitor at 9600 and type h for help, then m for maintenance.
2. Type p for status and i to scan I2C. Confirm addresses 41 and 42 decimal (0x29, 0x2A). Use r to reinitialize sensors after correcting a fault.
3. Move a target in front of the ToF. Confirm real distance changes. Apply known weights and check readings against the stored calibration: zeroOffset=19714, calibrationFactor=686.6369 counts/g. Recalibrate if the mechanical installation changed.
4. Check dry/wet spill readings physically. Default D10 polarity is HIGH=wet. Verify this before allowing pump power.
5. Verify AUTO green, MAINTENANCE blue and SLEEP red. Check website Wake actually wakes the AVR through ESP GPIO2 to D2, including after ESP restart. USB console input alone does not wake AVR power-down.
6. Reconnect pump only after these checks. With adequate real liquid and a dry spill detector, perform one supervised manual dispense. Confirm the pump stops and measured before/after weight is logged.
7. In AUTO, approach below 120 mm. Remove the hand to at least 150 mm before another cycle. The cooldown is 3 seconds. The default pulse is 800 ms, not a guaranteed number of grams. Determine dose experimentally with your actual pump and fluid.
8. Disconnect Wi-Fi while keeping both boards powered. Confirm real events accumulate, then restore Wi-Fi and check that the queue drains without duplicate database rows. Repeat with a restart between capture and upload. Export CSV to inspect records.

## Debugging

At 9600 baud on the Pro Mini: h help; p status; i I2C scan in maintenance; r sensor reinitialization in maintenance; d debug toggle; a auto; m maintenance; s sleep; x stop pump. No USB debug command starts the pump. Debug output includes real readings, validity, mode, queued events and missed log attempts. The dashboard also exposes HTTP status, Wi-Fi RSSI, heap, flash capacity, free storage, queue health and MCU state.

## Offline records and limits

Events are recorded on state changes, with a periodic record every three minutes. A 24-record EEPROM journal bridges MCU-to-ESP interruptions. The ESP acknowledges an MCU record only after durable local storage; the server acknowledges only after database commit. Replay uses stable event IDs and database deduplication.

Storage is finite. New dispensing is blocked when the MCU queue lacks reserved space or journal health fails. Status/periodic attempts can be missed when full; the missed-attempt counter is per MCU boot. ESP storage capacity depends on partition size and record volume; no 12/36-hour retention guarantee is implied. Do not format a filesystem containing unsent records.

The EEPROM layout differs from the earlier Actual release. Back up needed logs and complete any pending commands before migration. Never clear EEPROM to fix a command issue without planning EVENT_EPOCH migration. A restart does not resume a partially completed pump pulse.

Gateway timestamps reflect receipt by the ESP; MCU uptime is retained separately. Offline cold starts may have no UTC until NTP succeeds. Sleep durations based on gateway receipts are approximate, and interrupted/unknown intervals remain unconfirmed.

## Dependencies and licensing

Bundled: Pololu VL53L0X 1.3.1 and SparkFun NAU7802 1.0.6; their license files are retained beside their source. External: ArduinoJson 6.21.5 (MIT), installed through Library Manager. Arduino core libraries still come from the selected board package.
