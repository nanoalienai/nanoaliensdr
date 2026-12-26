# NEXUS SDR

Modular bidirectional RF observatory and controlled packet-test platform.

## Release candidate source

The firmware, radio driver, dashboard, PlatformIO configuration, and transmission design notes are committed in this repository. A downloadable release-candidate ZIP is also available in this conversation.

## Current scope

- ESP32 / ESP32-S3 / ESP32-C3 PlatformIO targets
- nRF24L01+ bounded packet transmission: fixed channel 76 (2476 MHz), minimum PA, 1% rolling 60-second estimated airtime budget, 250 ms minimum interval, 1–32 byte payloads
- CC1101 adapter remains unavailable pending pinned-library integration and hardware validation
- RTL-SDR remains receive-only

## Build

Install PlatformIO and run `pio run -e esp32dev`, `pio run -e esp32s3`, or `pio run -e esp32c3` from the extracted project directory.

## Validation status

This is an engineering release candidate, not a hardware-validated release. GPIO mappings are placeholders and must be checked against the exact carrier-board schematic. Firmware has not yet been compiled or tested on physical devices. Use packet TX only with devices you own or are authorized to test, and check applicable radio requirements for your hardware, antenna, and operating conditions.
