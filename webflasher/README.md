# NEXUS Web Flasher

The web flasher is the browser-based installation path for prebuilt NEXUS firmware.

- Connect uses Web Serial after a user-approved port selection.
- The ROM loader identifies the actual ESP32 chip.
- The flasher maps classic ESP32/WROOM, ESP32-S3, and ESP32-C3 to matching prebuilt firmware packages.
- Every binary is SHA-256 checked before it is written.
- Each target package includes bootloader, partition table, boot_app0, application, and LittleFS images with their flash offsets.
- GitHub Actions builds the packages and publishes the static flasher plus binaries to GitHub Pages.

The browser must be served over HTTPS (or localhost). A serial port cannot be opened without a user gesture and browser permission. The flasher writes only listed image regions and does not erase the entire flash.

The CC1101-specific classic ESP32 profile is built as a separate package because USB chip identification cannot reveal whether a separate CC1101 module is physically wired to the board. The base ESP32 package is the automatic default.
