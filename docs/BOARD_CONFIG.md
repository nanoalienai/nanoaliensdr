# Board and wiring configuration

NEXUS supports three PlatformIO processor targets, but a processor target does not identify the pinout of every carrier board.

## nRF24L01+ connections

| nRF24L01+ | ESP32 firmware |
|---|---|
| VCC | Regulated 3.3 V only |
| GND | GND |
| CE | NEXUS_NRF_CE (default placeholder GPIO 4) |
| CSN / CS | NEXUS_NRF_CSN (default placeholder GPIO 5) |
| SCK | Board SPI SCK, or NEXUS_SPI_SCK |
| MISO | Board SPI MISO, or NEXUS_SPI_MISO |
| MOSI | Board SPI MOSI, or NEXUS_SPI_MOSI |

Do not assume GPIO 4/5 or default SPI pins are safe on every ESP32, S3, or C3 board. Check the board schematic and avoid flash, PSRAM, USB, strapping, and other reserved pins. Use short wires for initial tests. Place local decoupling at the module; PA/LNA variants can have higher current peaks than a bare nRF24 module.

## PlatformIO overrides

Add compile definitions under the specific environment in platformio.ini. Replace every placeholder with pins verified for your exact board:

    [env:esp32s3]
    platform = espressif32
    board = esp32-s3-devkitc-1
    build_flags =
      -D NEXUS_NRF_CE=YOUR_CE_GPIO
      -D NEXUS_NRF_CSN=YOUR_CSN_GPIO
      -D NEXUS_SPI_SCK=YOUR_SCK_GPIO
      -D NEXUS_SPI_MISO=YOUR_MISO_GPIO
      -D NEXUS_SPI_MOSI=YOUR_MOSI_GPIO

The YOUR_*_GPIO values above are placeholders, not literal C++ constants. Remove the SPI overrides to use the board package's default SPI pins.

## Module detection limits

The firmware checks whether the nRF24 responds on SPI. That detects a functioning radio IC, not the antenna type, RF front-end quality, module authenticity, or exact board wiring. Passive antennas do not identify themselves. Smart modules require a defined identification bus/protocol before automatic identification is possible.

## CC1101 optional transceiver

The CC1101 adapter is disabled by default. Enabling it requires three compile-time pins for the exact carrier board; the firmware intentionally refuses to guess them. Define `NEXUS_ENABLE_CC1101=1`, `NEXUS_CC1101_CS`, `NEXUS_CC1101_GDO0`, and `NEXUS_CC1101_GDO2`. The CI-only `esp32dev_cc1101` environment uses GPIO 17/27/26 as a compile profile; confirm these are free on your specific ESP32-WROOM carrier before using that mapping on hardware.

The current CC1101 profile is 433.92 MHz, RadioLib default 2-FSK packet configuration, up to 32 bytes, and a fixed 0 dBm output setting for bounded packet tests. Receive and transmit peers must use matching modulation, bitrate, deviation, and sync word. No direct-mode carrier or arbitrary waveform mode is exposed.
