#!/usr/bin/env python3
"""Forward RTL-SDR unsigned 8-bit interleaved IQ samples to NEXUS over UDP.

Example:
  rtl_sdr -f 100000000 -s 1024000 -g 20 - | python tools/rtl_sdr_udp.py 192.168.4.1
The SDR host must join the NEXUS-SDR access point first.
"""
import argparse
import socket
import sys

CHUNK = 512  # 256 complex samples, unsigned 8-bit I then Q

def main():
    p = argparse.ArgumentParser()
    p.add_argument("device", help="NEXUS AP address, normally 192.168.4.1")
    p.add_argument("--port", type=int, default=9000)
    args = p.parse_args()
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
