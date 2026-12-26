# NEXUS SDR

NEXUS is a modular ESP32 radio observatory and controlled packet-test platform. It supports native low-rate packet radios, Wi-Fi/BLE observation, and an external RTL-SDR IQ ingest bridge. It is an engineering build, not a calibrated or certified wideband SDR.

## Implemented software

- PlatformIO targets for ESP32-WROOM/classic ESP32, ESP32-S3, and ESP32-C3.
- Device-hosted Wi-Fi AP and LittleFS mobile dashboard at `http://192.168.4.1`.
- Runtime ESP32 chip/revision/flash/PSRAM reporting.
- nRF24L01+ detection, dynamic-payload RX, 126-channel binary RPD activity scan, and bounded packet TX.
- Optional CC1101 RadioLib packet RX/TX adapter, compiled in a dedicated CI target; enable only with explicit board-specific CS/GDO pins.
- Wi-Fi network observation and passive BLE advertisement scanning.
- UDP IQ ingest, DC removal, Hann window, 256-point complex radix-2 FFT, and a 48-row rolling waterfall buffer.
- RTL-SDR host-side UDP bridge with center-frequency and sample-rate metadata.
- Rolling airtime accounting, fixed test profiles, API telemetry, static integration checks, and CI build matrix.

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

Upload the LittleFS image after the firmware. The GitHub Actions matrix is configured for all four environments. Its latest run has remained queued; a successful compile has not yet been confirmed.

## Connect and configure

The development AP is `NEXUS-SDR`, password `nexus-change-me`. Change this password before deployment. Join the AP and browse to `http://192.168.4.1`. The local HTTP API currently has no authentication; do not bridge it to an untrusted network.

See [docs/BOARD_CONFIG.md](docs/BOARD_CONFIG.md) for wiring and pin configuration. Classic ESP32/S3 use default CE/CSN GPIO 4/5 unless overridden. ESP32-C3 uses CE=10, CSN=7, SCK=4, MISO=5, MOSI=6. Verify all pins against the exact carrier schematic. Ordinary antennas cannot identify themselves; the firmware detects radio IC responses, not passive antenna types or unknown carrier routing.

To enable CC1101, define `NEXUS_ENABLE_CC1101=1` and set `NEXUS_CC1101_CS`, `NEXUS_CC1101_GDO0`, and `NEXUS_CC1101_GDO2`. The firmware deliberately refuses to guess these pins. Its current packet profile is fixed to 433.92 MHz, up to 32 bytes, 0 dBm TX, and the shared rolling airtime guard. RX/TX peers must use compatible modulation, bitrate, deviation, and sync word. Confirm that your exact equipment configuration and intended use are permitted before transmitting.

## API

- `GET /api/status` — chip identity, module state, radio counters, TX/RX telemetry, airtime accounting.
- `GET /api/scan/nrf24` — 126 binary RPD samples; RPD is not calibrated RSSI or IQ.
- `GET /api/observe/wifi` — Wi-Fi beacon/network metadata.
- `GET /api/observe/ble` — passive BLE advertisement metadata.
- `GET /api/iq/spectrum` — 256 FFT bins and recent waterfall rows.
- `POST /api/iq/config` — center frequency and sample-rate metadata.
- `POST /api/tx/packet` — fixed-profile nRF24 test packet.
- `POST /api/tx/cc1101/packet` — fixed-profile CC1101 packet when enabled.

## RTL-SDR IQ bridge

The ESP32 is not a USB host for the RTL2832U dongle. Run RTL-SDR on a separate Linux host joined to the NEXUS AP:

```sh
rtl_sdr -f 100000000 -s 250000 -g 20 - | \
  python tools/rtl_sdr_udp.py 192.168.4.1 \
  --center-frequency-hz 100000000 --sample-rate-hz 250000
```

The bridge forwards 512-byte UDP datagrams, each containing 256 unsigned 8-bit interleaved I/Q pairs, to port 9000. The ESP32 removes DC offset, applies a Hann window, computes a full 256-point complex FFT, and stores up to 48 waterfall rows. The displayed magnitude is relative, not calibrated dBm. Effective bandwidth and sample rate depend on the external SDR and host bridge.

## TX behaviour and limits

nRF24 test TX is fixed to channel 76 (2476 MHz), 250 kbps, minimum PA, auto-ack, and 1–32 byte payloads. CC1101 test TX is fixed to the adapter profile described above. Both share a 250 ms minimum interval and rolling 1% estimated-airtime budget. Failed sends remain charged to the budget. These software limits are conservative test controls, not RF calibration, certification, or a substitute for local equipment/frequency/power requirements. Use only with devices you own or are authorized to test.

## Validation status

The code and integration paths are committed, but no successful PlatformIO run or physical bench validation has yet been confirmed in this environment. An earlier GitHub Actions run remains queued, and no run is currently associated with the latest repository head, so compiler output for the current source is still unverified. Hardware-dependent items still requiring bench verification include actual SPI pin routing, nRF24/CC1101 packet interoperability, RF output level, Wi-Fi/BLE coexistence under load, and sustained RTL-SDR UDP throughput.
