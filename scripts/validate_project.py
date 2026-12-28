from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
required = [
    'platformio.ini', 'src/main.cpp', 'src/radio/Nrf24Tx.h',
    'src/security/TxPolicy.h', 'src/security/TxRuntimeGuard.h',
    'src/security/TxProfileConfig.h', 'src/radio/Cc1101Adapter.h',
    'src/observe/LocalRadioScan.h', 'src/signal/IqSpectrum.h', 'src/storage/ExperimentStore.h', 'data/index.html',
]
missing = [p for p in required if not (ROOT / p).is_file()]
if missing:
    raise SystemExit('Missing required files: ' + ', '.join(missing))

main = (ROOT / 'src/main.cpp').read_text()
driver = (ROOT / 'src/radio/Nrf24Tx.h').read_text()
cc = (ROOT / 'src/radio/Cc1101Adapter.h').read_text()
ui = (ROOT / 'data/index.html').read_text()
dsp = (ROOT / 'src/signal/IqSpectrum.h').read_text()
config = (ROOT / 'platformio.ini').read_text()

for header in re.findall(r'#include "([^"]+)"', main):
    if header.startswith(('radio/', 'security/', 'observe/', 'signal/')) and not (ROOT / 'src' / header).is_file():
        raise SystemExit(f'Unresolved project include: {header}')

for route in ['/api/status', '/api/experiments', '/api/scan/nrf24', '/api/tx/packet', '/api/observe/wifi', '/api/observe/ble', '/api/tx/cc1101/packet', '/api/iq/spectrum', '/api/diagnostics/radios']:
    if route not in main:
        raise SystemExit(f'Missing firmware route: {route}')
for method in ['begin()', 'send(', 'pollReceive(', 'scanActivity(']:
    if method not in driver:
        raise SystemExit(f'Missing radio driver method: {method}')
for env in ['esp32dev', 'esp32s3', 'esp32c3', 'esp32dev_cc1101']:
    if f'[env:{env}]' not in config:
        raise SystemExit(f'Missing PlatformIO target: {env}')
for field in ['attempts', 'acknowledged', 'failures', 'airtime_reserved_us']:
    if f'"{field}"' not in main:
        raise SystemExit(f'Missing status telemetry field: {field}')
for route in ['/api/status', '/api/scan/nrf24', '/api/tx/packet', '/api/observe/wifi', '/api/observe/ble', '/api/iq/spectrum', '/api/diagnostics/radios']:
    if route not in ui:
        raise SystemExit(f'Dashboard does not reference API route: {route}')
if 'NEXUS_TX_MAX_DUTY_PERCENT' not in main or 'txRuntimeGuard.reserve(estimate,NEXUS_TX_MAX_DUTY_PERCENT' not in main:
    raise SystemExit('TX runtime guard is not connected to the configured hard ceiling')
if 'ccsend' not in ui or '/api/tx/cc1101/packet' not in ui:
    raise SystemExit('CC1101 test transmit UI is missing')
if 'power_profile' not in main or 'power_profile' not in ui:
    raise SystemExit('Dashboard and API power profile contract is inconsistent')
for token in ['NimBLEDevice::init', 'cc1101.begin', 'handleCc1101Transmit', 'transmitTestPacket']:
    if token not in main:
        raise SystemExit(f'Missing integration hook: {token}')
if 'WiFiUdp' in dsp or 'rtl_sdr' in ui:
    raise SystemExit('Host-fed IQ transport must not be part of the native IQ pipeline')
if 'native_capture_backend_pending' not in main or 'const int16_t* iq' not in dsp:
    raise SystemExit('Native IQ API or frame-based DSP interface is missing')
# Dashboard JavaScript syntax is checked by the browser-side integration workflow.
if 'ExperimentStore' not in main or 'experimentStore.begin()' not in main or 'experimentStore.append(kind,note,&in)' not in main:
    raise SystemExit('Durable experiment journal is not connected to firmware APIs')
if 'CRC32' not in main or 'crc32(' not in (ROOT / 'src/storage/ExperimentStore.h').read_text() or 'telemetry' not in (ROOT / 'src/storage/ExperimentStore.h').read_text():
    raise SystemExit('Experiment journal integrity checks are missing')
if 'NEXUS_SPI_SCK' not in main or 'carrier_profile' not in main:
    raise SystemExit('Carrier pin profile telemetry is missing')
if 'NEXUS_NRF_SPI_SCK' not in main or 'nrfCarrierSpi.begin' not in main or 'radio_.begin(spi_)' not in driver:
    raise SystemExit('Dual-SPI carrier profile is not wired to the nRF24 driver')
if '/api/diagnostics/radios' not in main or 'selfTest(' not in driver:
    raise SystemExit('Live radio register diagnostics are missing')
for field in ['txAttempts()', 'txAcknowledged()', 'txNoAck()', 'rxPackets()', 'malformedRx()', 'lastRxPipe()']:
    if field not in driver or field not in main:
        raise SystemExit(f'Missing nRF24 traffic diagnostic: {field}')
if 's.nrf24.tx_no_ack' not in ui or 's.nrf24.malformed_rx' not in ui:
    raise SystemExit('Dashboard does not expose nRF24 traffic diagnostics')
for field in ['txAttempts()', 'txSuccess()', 'txFailures()', 'rxPackets()', 'rxFailures()', 'malformedRx()']:
    if field not in cc or field not in main:
        raise SystemExit(f'Missing CC1101 packet diagnostic: {field}')
if 'experimentload' not in ui or 'experimentsave' not in ui or '/api/experiments' not in ui:
    raise SystemExit('Experiment journal dashboard controls are missing')
if 's.cc1101.tx_failures' not in ui:
    raise SystemExit('Dashboard does not expose CC1101 TX health')
for token in ['journalRadioEvent(', '"radio_tx"', '"radio_rx"', '"session_id"', 'experimentSessionId']:
    if token not in main:
        raise SystemExit(f'Automatic radio event journaling is missing: {token}')
if 'peeranttest' not in ui or "payload:'NEXUS_ANT_TEST'" not in ui:
    raise SystemExit('Explicit nRF24 peer/antenna test is missing')
for panel in ['spectrum', 'waterfall', 'constellation']:
    if f'id="{panel}"' not in ui:
        raise SystemExit(f'Missing restored visualization: {panel}')
print('NEXUS static integration checks passed.')
