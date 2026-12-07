# SENSITIZER

An IoT-based automated liquid dispenser using an Arduino Pro Mini and ESP-01S for sensor monitoring, automatic dispensing, and web-based control.

## Features

- Automatic hand detection and liquid dispensing
- Liquid weight and spill monitoring
- AUTO, MAINTENANCE, and SLEEP modes
- Low-power operation
- Offline event logging and synchronization
- Web dashboard with event history and CSV export

## Setup

1. Install Arduino IDE, AVR and ESP8266 board packages, and ArduinoJson 6.21.5.
2. Upload `ProMiniComplete.ino` to the Arduino Pro Mini.
3. Copy `Secrets.example.h` to `Secrets.h` and enter your Wi-Fi credentials and device API key locally.
4. Configure the existing PHP/MySQL server and import the supplied database update.
5. Upload `EspComplete.ino` to the ESP-01S.

See [START_HERE.md](START_HERE.md) for detailed setup and [VALIDATION.md](VALIDATION.md) for testing information.

## Web Interface

https://sensitizer.tech

