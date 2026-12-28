# NEXUS SDR

NEXUS is an ESP32-hosted modular radio observatory and controlled packet-test platform. The ESP32 runs the firmware, radio control, observation services, and mobile dashboard locally. A separate computer is not part of the operating architecture.

## Implemented software

- PlatformIO targets for ESP32-WROOM/classic ESP32, ESP32-S3, and ESP32-C3.
- Device-hosted Wi-Fi AP and LittleFS mobile dashboard at `http://192.168.4.1`.
- Runtime ESP32 chip/revision/flash/PSRAM reporting.
- nRF24L01+ detection, dynamic-payload RX, 126-channel binary RPD activity scan, and bounded packet TX.
- Optional CC1101 RadioLib packet RX/TX adapter, compiled in a dedicated CI target; enable only with explicit board-specific CS/GDO pins.
- Wi-Fi network observation and passive BLE advertisement scanning.
- Restored on-device IQ DSP interface and spectrum, waterfall, and constellation visualizations.
- Shared TX airtime accounting, fixed test profiles, API telemetry, static integration checks, and CI build matrix.

## RF fabric and agent architecture

The target system architecture is documented in [RF Fabric, Agent Runtime, and Knowledge Architecture](docs/architecture/RF_FABRIC_AND_AGENT_RUNTIME.md). It defines the ESP32 shared Wi-Fi/BLE RF chain, independent nRF24 and CC1101 chains, array scheduling, per-chain antenna diagnostics, agent operators, tiered virtual memory, data provenance, and implementation gaps. It is an architecture target; it does not imply that pending hardware drivers or agent services are already implemented.

## Native ESP32 RF capture

NEXUS is intended to use the ESP32's own RF front end and on-chip sample-dump path as its primary 2.4 GHz IQ source. No external RTL-SDR or computer-side IQ forwarder is part of the architecture. The dashboard retains spectrum, waterfall, and constellation views. The DSP pipeline accepts signed I/Q frames directly from a native capture driver and is independent of transport.

The native chip-specific capture driver is not yet implemented or hardware-verified. The API therefore reports capture inactive until real samples are supplied. Classic ESP32, ESP32-S3, and ESP32-C3 require separate handling for capture registers, reserved SRAM, memory ownership, PHY setup, and capture timing. Do not claim continuous gap-free capture on targets that only support burst snapshots.

The nRF24L01+ and CC1101 remain independent packet-radio instruments. Their channel activity and RSSI observations are not raw IQ and are not represented as the ESP32 receiver's spectrum.

## Web flasher

A browser-based flasher is defined in `webflasher/`. The GitHub Actions workflow `.github/workflows/platformio.yml` builds the classic ESP32, ESP32-S3, ESP32-C3, and classic ESP32 + CC1101 firmware packages, then publishes the flasher and its prebuilt binaries to GitHub Pages. Once Pages deployment is enabled for the repository, open:

`https://nanoalienai.github.io/nanoaliensdr/`

Connect the board over USB, approve the browser serial-port prompt, and let the flasher detect the chip and choose its firmware. Each binary is SHA-256 verified before flashing. The first published package becomes available only after the firmware build workflow succeeds.
