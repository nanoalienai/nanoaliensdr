# NEXUS SDR

NEXUS is a modular ESP32 radio observatory and controlled packet-test platform. This repository is an engineering build; it is not a certified, calibrated, or hardware-validated wideband SDR.

## Current firmware capabilities

- Classic ESP32, ESP32-S3, and ESP32-C3 PlatformIO targets.
- Device-hosted Wi-Fi access point and LittleFS-hosted mobile dashboard.
- nRF24L01+ radio detection.
- nRF24 dynamic-payload receive path using the shared test pipe address `NXST1`.
- 126-channel nRF24 RPD activity scan. RPD is a binary threshold indication, not calibrated RSSI, spectral power, or IQ.
- Controlled nRF24 packet transmission at channel 76 (2476 MHz), 250 kbps, minimum PA, auto-ack, and 1–32 byte payloads.
- Separate TX attempts, peer ACKs, failures, and RX packet counters.
- Rolling 60-second estimated-airtime budget (1%) and 250 ms minimum interval.
- JSON status, scan, and packet-transmit endpoints.

## Targets and build

Install PlatformIO Core, then:

```sh
pio run -e esp32dev
pio run -e esp32s3
pio run -e esp32c3
pio run -e esp32dev -t upload
pio run -e esp32dev -t uploadfs
pio device monitor -b 115200
```

Upload the LittleFS image after firmware upload. GitHub Actions is configured to compile all three targets and build the filesystem image; successful CI completion is still pending.

## Connect

The development access point is `NEXUS-SDR` with password `nexus-change-me`. Change the password in `src/main.cpp` before deployment. Join the AP and open `http://192.168.4.1`. The device currently exposes an unauthenticated local HTTP API; do not bridge it to untrusted networks.

## Hardware and pin configuration

Default nRF24 CE/CSN values are placeholders (GPIO 4/5); SPI uses the board's Arduino defaults. These pins are not guaranteed to suit every ESP32 carrier board. Inspect the exact board schematic, avoid flash/PSRAM/strapping pins, and change `NEXUS_NRF_CE` / `NEXUS_NRF_CSN` before wiring. Use a stable 3.3 V supply and local decoupling at the radio module. Do not power an nRF24 PA/LNA module from an inadequately rated 3.3 V regulator.

The ESP32 target environment selects the processor family, but it does not automatically discover a board's pin routing. Ordinary antennas cannot identify themselves. Smart accessories need an identification interface to be auto-detected.

## API

- `GET /api/status` — firmware, radio capabilities, TX/RX counters, last packet, and airtime accounting.
- `GET /api/scan/nrf24` — 126 binary RPD channel samples.
- `GET /api/observe/wifi` — nearby Wi-Fi beacon/network metadata.
- `GET /api/observe/ble` — passive BLE advertisement metadata.
- `GET /api/iq/spectrum` — FFT bins and recent waterfall rows.
- `POST /api/tx/packet` — bounded nRF24 packet test.
- `POST /api/tx/cc1101/packet` — bounded CC1101 packet test when the optional driver is enabled. JSON body: `{"payload":"NEXUS_TEST","frequency_mhz":2476,"power_profile":"minimum","duty_percent":1}`.

For RTL-SDR IQ input, join the NEXUS AP from a Linux host and run `rtl_sdr -f 100000000 -s 1024000 -g 20 - | python tools/rtl_sdr_udp.py 192.168.4.1 --center-frequency-hz 100000000 --sample-rate-hz 1024000`. This is a UDP IQ ingest bridge; the ESP32 does not act as a USB host for an RTL2832U dongle. Each UDP datagram contains exactly 256 unsigned 8-bit I/Q pairs (512 bytes). The ESP32 removes DC offset, applies a Hann window, computes a 256-point complex radix-2 FFT, and retains up to 48 waterfall rows. The FFT is relative display processing, not calibrated power measurement or a wideband receiver implemented by the ESP32 itself.

To enable the CC1101 receive adapter, define `NEXUS_ENABLE_CC1101=1` and assign `NEXUS_CC1101_CS`, `NEXUS_CC1101_GDO0`, and `NEXUS_CC1101_GDO2` to pins verified for the board. Its current receive profile is 433.92 MHz, 4.8 kbps 2-FSK defaults. The CC1101 adapter supports bounded packet RX and TX at the fixed 433.92 MHz test profile, 0 dBm output, 1–32 byte payloads, and the shared rolling airtime guard. Enable it only with verified pins and confirm the selected frequency and power are permitted for your equipment and location. nRF24 remains independently available on its fixed test profile.

The TX profile is intentionally fixed to channel 76 (2476 MHz), minimum PA, 250 kbps, and up to 32 bytes. The API's power_profile value selects RF24_PA_MIN; it is not a calibrated dBm setting. Software airtime accounting is an estimate, not a calibrated RF measurement or regulatory certification. Test only with devices you own or are authorized to operate, and verify local frequency, power, antenna, and equipment requirements.

## Radio support matrix

| Radio | RX / observe | TX | State |
|---|---|---|---|
| nRF24L01+ | Fixed-pipe packet RX; binary RPD channel scan | Bounded packet test | Implemented in source; compile/bench validation required |
| CC1101 | Not implemented | Not enabled | Pending validated driver integration |
| RTL-SDR | External host integration only | No | Receive-only hardware |
| ESP32 Wi-Fi / BLE | Not implemented in this firmware | Not implemented | Future module |

## Validation status

The source has not yet passed a successful build matrix in this development session. The previous CI run failed because `src/security/TxProfileConfig.h` was missing; that header and related integration fixes have now been committed. A subsequent successful CI run and physical bench test are still required before calling this a completed release. No claim is made that wideband IQ capture, calibrated spectrum analysis, Wi-Fi/BLE scanning, or CC1101 support is complete.
