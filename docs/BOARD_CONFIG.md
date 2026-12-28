# Board and wiring configuration

A PlatformIO processor target selects the ESP32 family, not the exact carrier-board layout. NEXUS reports the chip model, revision, flash size, PSRAM size, and CPU clock at runtime. Verify pin availability against the schematic for the physical board in hand.

## nRF24L01+ wiring

| Module pin | Classic ESP32 / ESP32-S3 | ESP32-C3 default |
|---|---|---|
| VCC | Regulated 3.3 V | Regulated 3.3 V |
| GND | GND | GND |
| CE | GPIO 4 | GPIO 10 |
| CSN | GPIO 5 | GPIO 7 |
| SCK | Board default SPI | GPIO 4 |
| MISO | Board default SPI | GPIO 5 |
| MOSI | Board default SPI | GPIO 6 |

These are starting profiles, not universal pinout guarantees. ESP32-C3 defaults are selected in firmware to avoid colliding with the C3 SPI bus. For classic ESP32/S3, NEXUS uses the Arduino core's default SPI mapping unless all three `NEXUS_SPI_SCK`, `NEXUS_SPI_MISO`, and `NEXUS_SPI_MOSI` definitions are supplied.

Use short wires for initial tests and local decoupling at the radio. PA/LNA nRF24 modules can have higher current peaks than bare modules; do not use an undersized 3.3 V regulator. Avoid pins reserved for flash, PSRAM, USB, strapping, or onboard peripherals.

## PlatformIO pin overrides

Example only; replace the placeholders with verified GPIO numbers for the actual board:

```ini
[env:esp32s3]
platform = espressif32
board = esp32-s3-devkitc-1
build_flags =
  -D NEXUS_NRF_CE=YOUR_CE_GPIO
  -D NEXUS_NRF_CSN=YOUR_CSN_GPIO
  -D NEXUS_SPI_SCK=YOUR_SCK_GPIO
  -D NEXUS_SPI_MISO=YOUR_MISO_GPIO
  -D NEXUS_SPI_MOSI=YOUR_MOSI_GPIO
```

## CC1101 wiring

CC1101 is disabled by default. When enabling it, the firmware requires explicit definitions for all three pins and will fail compilation rather than guess:

- `NEXUS_ENABLE_CC1101=1`
- `NEXUS_CC1101_CS`
- `NEXUS_CC1101_GDO0`
- `NEXUS_CC1101_GDO2`

The pictured ESP32 + NRF24L01 dual-socket carrier matches a published pin map: left socket CSN=15, MOSI=13, SCK=14, MISO=12, CE=16; right socket CSN=5, MOSI=23, SCK=18, MISO=19, CE=4. The NEXUS `esp32dev_cc1101` profile assigns the nRF24 to the left socket and the CC1101 to the right socket. These are separate SPI buses: nRF24 uses HSPI (SCK=14, MISO=12, MOSI=13); CC1101 uses VSPI (SCK=18, MISO=19, MOSI=23). The right socket's IRQ line maps to GPIO2 (CC1101 GDO0) and its CE line maps to GPIO4 (CC1101 GDO2); CSN is GPIO5. The nRF24 left-socket IRQ is unused. This profile assumes the module pin order aligns with the carrier's printed 2x4 socket labels. Confirm orientation and continuity before applying power; do not force a module into a reversed socket. If the CC1101 is not in the right socket, this profile does not apply.

The CC1101 test profile is fixed at 433.92 MHz, up to 32 payload bytes, and 0 dBm output. Radio peers must use matching modulation, bitrate, deviation, and sync word. The code does not expose direct carrier or arbitrary waveform transmission.

## Detection limits

nRF24 and CC1101 detection probes the configured SPI connections. It cannot infer unknown carrier-board routing or identify a passive antenna. ESP32 chip identity is available at runtime; carrier-board identity and pin routing require a known board profile, explicit configuration, or a smart accessory with an identification interface.


## Native ESP32 RF capture

The ESP32's integrated RF front end is the primary 2.4 GHz IQ receiver. The intended NEXUS pipeline is:

1. Initialize and tune the ESP32's own RF receiver.
2. Reserve the exact chip-specific SRAM region used by the internal sample-dump engine so the heap, task stacks, and static data cannot overlap it.
3. Configure the chip-specific dump registers and SRAM ownership, capture a bounded IQ burst, and return memory ownership safely.
4. Decode the captured I/Q words into signed complex samples and pass them to the transport-independent DSP pipeline.
5. Run FFT, waterfall history, constellation, peak tracking, and signal measurements on the ESP32; serve results directly from the local dashboard.

Classic ESP32, ESP32-S3, and ESP32-C3 have different memory maps, ownership registers, dump-control registers, and capture limits. They must have separate backends selected from the actual chip target. Snapshot capture is the baseline; continuous capture must only be enabled on a chip and memory layout that can sustain it without overrunning unread banks.

The current firmware has restored the DSP interface and spectrum, waterfall, and constellation dashboard, but the native capture backend is not yet implemented or hardware-verified. The API reports capture inactive until actual samples are supplied. It must never show synthetic samples or samples forwarded by a separate computer as live device capture.

The nRF24L01+ and CC1101 remain independent radio instruments. They contribute packet, channel-activity, and RSSI observations through their own drivers; they are not substitutes for the ESP32's raw-IQ receiver.
