# NEXUS SDR

NEXUS is an ESP32-hosted modular radio observatory and controlled packet-test platform. The ESP32 runs the firmware, radio control, observation services, and mobile dashboard locally. A separate computer is not part of the operating architecture.

## Implemented software

- PlatformIO targets for ESP32-WROOM/classic ESP32, ESP32-S3, and ESP32-C3.
- Device-hosted Wi-Fi AP and LittleFS mobile dashboard at `http://192.168.4.1`.
- Runtime ESP32 chip/revision/flash/PSRAM reporting.
- nRF24L01+ detection, dynamic-payload RX, 126-channel binary RPD activity scan, and bounded packet TX.
- Optional CC1101 RadioLib packet RX/TX adapter, compiled in a dedicated CI target; enable only with explicit board-specific CS/GDO pins.
- Wi-Fi network observation and passive BLE advertisement scanning.
- Shared TX airtime accounting, fixed test profiles, API telemetry, static integration checks, and CI build matrix.

## Architecture boundary: native radio observation versus wideband IQ

The core firmware does not accept IQ samples from a PC, USB dongle host process, or UDP forwarder. The earlier host-side RTL-SDR bridge and IQ dashboard path have been removed.

The nRF24L01+ and CC1101 are packet transceivers. They do not expose a continuous raw-IQ stream to the ESP32. Their channel/packet observations must not be represented as calibrated wideband spectrum data. Wi-Fi and BLE scanning likewise return protocol-level observations, not raw RF samples.

A true wideband FFT/waterfall requires a directly attached receiver/front end that provides I/Q samples through an interface and data rate the selected ESP32 can sustain. The current WROOM/S3/C3 + nRF24 + CC1101 hardware list does not include such a source. In particular, the firmware will not pretend that a remote host stream is autonomous capture. A future IQ receiver driver must own its hardware acquisition path (for example, a suitable low-rate quadrature receiver plus external ADC/I2S or parallel capture hardware), declare its supported bandwidth, and feed the on-device DSP pipeline. That hardware has not yet been selected or validated, so wideband IQ is explicitly not claimed as implemented.

## Build

Install PlatformIO Core:

```sh
pio run -e esp32dev
pio run -e esp32s3
pio run -e esp32c3
pio run -e esp32dev_cc1101
pio run -e esp32dev -t upload
pio run -e esp32dev -t uploadfs
pio device monitor -b 115200
```

Upload the LittleFS image after the firmware. The GitHub Actions matrix is configured for all four environments. A successful compile for the current source has not yet been confirmed.

## Connect and configure

The development AP is `NEXUS-SDR`, password `nexus-change-me`. Change this password before deployment. Join the AP and browse to `http://192.168.4.1`. The local HTTP API currently has no authentication; do not bridge it to an untrusted network.

See [docs/BOARD_CONFIG.md](docs/BOARD_CONFIG.md) for wiring and pin configuration. Classic ESP32/S3 use default CE/CSN GPIO 4/5 unless overridden. ESP32-C3 uses CE=10, CSN=7, SCK=4, MISO=5, MOSI=6. Verify all pins against the exact carrier schematic. Ordinary antennas cannot identify themselves; the firmware detects radio IC responses, not passive antenna types or unknown carrier routing.

To enable CC1101, define `NEXUS_ENABLE_CC1101=1` and set `NEXUS_CC1101_CS`, `NEXUS_CC1101_GDO0`, and `NEXUS_CC1101_GDO2`. The firmware deliberately refuses to guess these pins. Its current packet profile is fixed to 433.92 MHz, up to 32 bytes, 0 dBm TX, and the shared rolling airtime guard. RX/TX peers must use compatible modulation, bitrate, deviation, and sync word. Confirm that your exact equipment configuration and intended use are permitted before transmitting.

## API

- `GET /api/status` — chip identity, module state, radio counters, TX/RX telemetry, airtime accounting.
- `GET /api/scan/nrf24` — 126 binary RPD samples; RPD is not calibrated RSSI or IQ.
- `GET /api/observe/wifi` — Wi-Fi beacon/network metadata.
- `GET /api/observe/ble` — passive BLE advertisement metadata.
- `POST /api/tx/packet` — fixed-profile nRF24 test packet.
- `POST /api/tx/cc1101/packet` — fixed-profile CC1101 packet when enabled.

## TX behaviour and limits

nRF24 test TX is fixed to channel 76 (2476 MHz), 250 kbps, minimum PA, auto-ack, and 1–32 byte payloads. CC1101 test TX is fixed to the adapter profile described above. Both share a 250 ms minimum interval and rolling 1% estimated-airtime budget. Failed sends remain charged to the budget. These software limits are conservative test controls, not RF calibration, certification, or a substitute for local equipment/frequency/power requirements. Use only with devices you own or are authorized to test.

## Validation status

The source integration has not yet passed a confirmed PlatformIO build in this environment, and physical bench validation remains outstanding. Hardware-dependent checks include actual SPI pin routing, nRF24/CC1101 packet interoperability, RF output level, and Wi-Fi/BLE coexistence under load.
