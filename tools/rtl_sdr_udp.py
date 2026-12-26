#!/usr/bin/env python3
"""Forward rtl_sdr unsigned 8-bit interleaved IQ samples to NEXUS over UDP.

Example:
  rtl_sdr -f 100000000 -s 1024000 -g 20 - | python tools/rtl_sdr_udp.py 192.168.4.1 --center-frequency-hz 100000000 --sample-rate-hz 1024000
The SDR host must join the NEXUS-SDR access point first.
"""
import argparse
import json
import socket
import sys
import urllib.request

CHUNK = 512  # 256 complex samples, unsigned 8-bit I then Q

def main():
    p = argparse.ArgumentParser()
    p.add_argument("device", help="NEXUS AP address, normally 192.168.4.1")
    p.add_argument("--port", type=int, default=9000)
    p.add_argument("--center-frequency-hz", type=int, default=0)
    p.add_argument("--sample-rate-hz", type=int, default=1024000)
    args = p.parse_args()
    config = json.dumps({
        "center_frequency_hz": args.center_frequency_hz,
        "sample_rate_hz": args.sample_rate_hz,
    }).encode()
    request = urllib.request.Request(
        f"http://{args.device}/api/iq/config", data=config,
        headers={"Content-Type": "application/json"}, method="POST"
    )
    with urllib.request.urlopen(request, timeout=5) as response:
        print("NEXUS IQ configuration:", response.read().decode(), file=sys.stderr)
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    total = 0
    while True:
        block = sys.stdin.buffer.read(CHUNK)
        if not block:
            break
        if len(block) != CHUNK:
            continue
        sock.sendto(block, (args.device, args.port))
        total += len(block)
        if total % (CHUNK * 100) == 0:
            print(f"Forwarded {total} IQ bytes", file=sys.stderr)

if __name__ == "__main__":
    main()
