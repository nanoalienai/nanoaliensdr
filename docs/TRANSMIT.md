# NEXUS controlled packet TX

The nRF24L01+ test driver uses a fixed 2.476 GHz channel setting (channel 76), minimum PA level, auto-ack, 250 kbps, 1–32 byte payloads, a 250 ms minimum interval and a rolling estimated airtime ceiling of 1% over 60 seconds. It is for short-range packet testing with an owned/authorized peer. A missing ACK does not prove no RF transmission occurred.

CC1101 is not enabled until the exact driver/library API and hardware profile are pinned and tested. RTL-SDR is receive-only. No continuous carrier, arbitrary waveform, jamming, deauthentication, spoofing or unauthorized interference features are provided.

The profile is not legal advice or a compliance determination. Verify the radio module, antenna, local frequency/power/duty requirements and carrier-board wiring before operating. The current code is an engineering candidate and requires compile and bench validation.
