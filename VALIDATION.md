# Validation — finalized 7 December 2026

The user confirmed R=D5, G=D6, B=D7, common cathode to GND. These match the configuration used in the successful builds below. Finalization changed documentation/comments only; executable code is unchanged. D7 does not provide hardware PWM; all three mode colors use steady digital levels.

Passed:
- Pro Mini 5 V/16 MHz build, Arduino AVR core 1.8.6: 21,362 bytes flash, 757 bytes static RAM, 1,291 bytes remaining for stack/locals.
- ESP8266 generic 1 MB/256 KB FS build, core 3.1.2: 30,736 bytes global RAM, 60,755 bytes IRAM including 32,768-byte cache, 429,308 bytes flash code.
- InitializeStorage compiled with the same ESP board settings.
- MCU host assertions for control modes, sleep/wake peripheral handling, journal acknowledgement, pump timing and blocking, reserved completion capacity, and corruption handling.
- ESP spool host assertions for partial tail writes, complete-record CRC faults, full storage, reset replay and segment rotation. Directory stub returns basenames as the real LittleFS implementation does.
- PHP 8.4 syntax lint for dashboard and API; dashboard JavaScript syntax check with the PHP-generated CSRF token replaced by a test string.
- Builds use the libraries inside each sketch; no global third-party library installation is required.

Not verified here: physical sensors, physical verification of the user-confirmed LED wiring/polarity, pulse dose, board power/current, GPIO wake circuit, live MariaDB integration, existing server authentication/configuration compatibility, or end-to-end HTTPS command handling on the user's devices. Host stubs test software logic; they are not evidence of actual hardware measurements. No retention-duration guarantee is asserted.

## Repository update: external ArduinoJson

The results above are historical and refer to the original bundled-library build. EspComplete now includes <ArduinoJson.h> and requires ArduinoJson 6.21.5 installed via Library Manager. No application logic was changed. The updated ESP build has not been recompiled or tested on hardware.
