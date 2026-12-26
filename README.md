# NEXUS SDR

NEXUS is a modular ESP32 radio observatory and controlled packet-test platform. This is an engineering build, not a certified or hardware-validated SDR.

## Targets
- Classic ESP32 (esp32dev)
- ESP32-S3 (esp32s3)
- ESP32-C3 (esp32c3)

## Implemented in this build
- Device-hosted Wi-Fi AP and HTTP dashboard served from LittleFS.
- nRF24L01+ detection and bounded packet TX using RF24, channel 76, 250 kbps, minimum PA, auto-ack and 1–32 byte payloads.
- Separate attempted-transmission and peer-acknowledgement telemetry.
- Rolling 60-second estimated-airtime budget and 250 ms minimum interval.
- Capability reporting that does not advertise CC1101 or RTL-SDR as transmitters.
- GitHub Actions build matrix.

## Build
Install PlatformIO Core:
```sh
pio run -e esp32dev
pio run -e esp32s3
pio run -e esp32c3
pio run -e esp32dev -t upload
pio run -e esp32dev -t uploadfs
pio device monitor -b 115200
```
Upload LittleFS after firmware upload to install the dashboard.

## Hardware
Default nRF24 CE/CSN values are placeholders (GPIO 4/5); SPI uses Arduino board defaults. Check the exact carrier-board schematic, avoid flash/PSRAM/strapping pins, and change pin definitions before wiring. Use a stable 3.3 V supply and suitable decoupling.

## Connect
AP: NEXUS-SDR, development password: nexus-change-me. Change it in src/main.cpp before deployment. Join the AP and open http://192.168.4.1. Do not expose the API to untrusted networks.

## Radio matrix
| Radio | RX | TX | Status |
|---|---|---|---|
| nRF24L01+ | Not implemented here | Bounded packet TX | Requires compile and bench test |
| CC1101 | Not implemented here | Not enabled | Awaiting validated library/hardware integration |
| RTL-SDR | External host only | No | Receive-only |
| ESP32 Wi-Fi/BLE | Native stack | Not implemented here | Planned |

The nRF24 test profile is fixed to channel 76 (2476 MHz), 250 kbps, minimum PA, auto-ack and 1–32 byte payloads. Runtime accounting limits estimated airtime to 1% per rolling 60 seconds and enforces a 250 ms minimum interval. These software limits are not calibrated RF measurements or regulatory certification. Test only with devices you own or are authorized to operate, and verify local frequency, power, antenna and equipment requirements.

## Validation
PlatformIO source and CI are published. Firmware compilation and physical radio testing must pass before deployment. GPIO maps are board-dependent. CC1101 and wideband SDR/IQ capture are not complete in this release.
