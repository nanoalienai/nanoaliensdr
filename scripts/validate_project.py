from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
required = [
    'platformio.ini', 'src/main.cpp', 'src/radio/Nrf24Tx.h',
    'src/security/TxPolicy.h', 'src/security/TxRuntimeGuard.h',
    'src/security/TxProfileConfig.h', 'src/radio/Cc1101Adapter.h',
    'src/observe/LocalRadioScan.h', 'data/index.html',
]
missing = [p for p in required if not (ROOT / p).is_file()]
if missing:
    print('Missing required files:', ', '.join(missing))
    sys.exit(1)

main = (ROOT / 'src/main.cpp').read_text()
driver = (ROOT / 'src/radio/Nrf24Tx.h').read_text()
ui = (ROOT / 'data/index.html').read_text()
config = (ROOT / 'platformio.ini').read_text()

for header in re.findall(r'#include "([^"]+)"', main):
    if header.startswith(('radio/', 'security/', 'observe/')) and not (ROOT / 'src' / header).is_file():
        raise SystemExit(f'Unresolved project include: {header}')

for route in ['/api/status', '/api/scan/nrf24', '/api/tx/packet', '/api/observe/wifi', '/api/observe/ble', '/api/tx/cc1101/packet']:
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
for route in ['/api/status', '/api/scan/nrf24', '/api/tx/packet', '/api/observe/wifi', '/api/observe/ble']:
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
for obsolete in ['IqSpectrum', 'iqSpectrum', '/api/iq/', 'rtl_sdr_udp.py', 'rtl_sdr']:
    if obsolete in main or obsolete in ui:
        raise SystemExit(f'Obsolete host-IQ path remains in core: {obsolete}')
print('NEXUS static integration checks passed.')
