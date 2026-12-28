# NEXUS RF Fabric, Agent Runtime, and Knowledge Architecture

Status: architecture target, not a claim that every subsystem is implemented.

## 1. Design principle

NEXUS is a local-first, multi-radio observatory and experimental instrument platform. It should reason about the device as a coordinated collection of physical RF chains, radio services, sensors, compute resources, memory pools, and software agents. It must expose the difference between measured data, inferred state, simulated output, and unavailable capabilities.

The design goal is not to imitate a single SDR project. It is to create a reproducible platform for observing, comparing, diagnosing, and learning from multiple radio architectures on the hardware actually present.

## 2. RF-chain model: ports are not protocols

The firmware must describe physical RF chains separately from logical radio services.

| RF chain | Services | Observable capabilities | Important limitation |
|---|---|---|---|
| Classic ESP32-WROOM 2.4 GHz chain | Wi-Fi and Bluetooth/BLE | Wi-Fi passive scan, channel metadata, RSSI, BSSID observations; BLE advertisements, RSSI, address/type metadata; supported promiscuous/monitor metadata where coexistence permits | Wi-Fi and Bluetooth generally share the ESP32's 2.4 GHz RF path and antenna. They are not two independent simultaneous antenna ports. Native raw IQ capture is not a supported public high-level API and remains unimplemented until a chip-specific method is proven. |
| nRF24L01+ 2.4 GHz chain | Proprietary packet radio | Register/configuration diagnostics, RX/TX packet tests, ACK telemetry, channel occupancy using RPD, address/pipe configuration, data-rate and PA configuration | RPD is a binary energy indication, not calibrated RSSI or IQ. It cannot identify arbitrary transmitters or demodulate Wi-Fi/BLE. |
| CC1101 sub-GHz chain | Configured sub-GHz packet radio | Register/status checks, packet RX/TX, RSSI, carrier sense and supported modulation/configuration diagnostics | Frequency range, modulation, data rate and legal TX settings depend on the actual module and regional rules. A configured 433.92 MHz profile is not universal. |

The user-facing dashboard may call these four logical radio services (ESP32 Wi-Fi, ESP32 BLE, nRF24, CC1101), but the hardware inventory must show the shared ESP32 RF chain and avoid claiming four independent physical antennas. If a particular board revision has separate external antenna connectors or RF switches, it must be detected from a verified board profile, not guessed.

## 3. Individual and array operation

Implement a resource scheduler with explicit capabilities and mutual-exclusion rules:

- Individual mode: select one service and expose its full safe control and diagnostic surface.
- Pair mode: schedule compatible observations across independent RF chains, such as nRF24 RPD snapshots alongside CC1101 RSSI/packet events.
- Survey array: rotate through configured bands/channels, time-stamp observations, retain calibration context, and report gaps caused by radio retuning or Wi-Fi/BLE coexistence.
- Correlation mode: align observations by monotonic timestamp and compare events without pretending that different radios measure the same quantity.
- Diagnostic mode: reserve resources for repeatable tests, pause background scans, and record the exact firmware, board profile, antenna, peer, and test conditions.
- Agent-selected mode: an operator may recommend a schedule, but hardware access and TX remain governed by a deterministic policy layer.

No software scheduler can create simultaneous independent RF reception from a single shared ESP32 RF chain. The scheduler must report concurrency limits rather than hide them.

## 4. Instrumentation and antenna verification

Every RF chain needs its own health record with:
- chip presence and identity where readable;
- SPI/I2C bus health, register read/write verification, reset state and configuration read-back;
- configured frequency/channel, bandwidth, modulation, data rate, PA setting and receive mode;
- antenna connector/port profile and whether the path is internal, external, switched or unknown;
- temperature/voltage observations when the board exposes them;
- receive event counts, packet error/ACK ratios, RSSI distributions and scan coverage;
- last test timestamp, test method, confidence, calibration state and explicit failure reason.

Antenna tests are tiered:
1. Electrical/driver checks: chip responds, configuration sticks, receive chain enters the expected state.
2. Peer-link checks: fixed peer, known distance/orientation, repeatable packet success/ACK and RSSI comparison. This measures link performance, not antenna gain in isolation.
3. Comparative tests: A/B known-good antenna and reference placement, repeated trials, distributions and confidence intervals.
4. RF metrology: VSWR, return loss, impedance and calibrated gain require a VNA, antenna analyzer, or calibrated measurement setup. Firmware must never fabricate these values from RPD or packet RSSI.

The ESP32 Wi-Fi/BLE shared chain should have separate service tests but one physical-chain health record. Its antenna/link checks should use passive observation and authorized known-network/peer comparisons, not unbounded active probing.

## 5. Agentic operating layer

The agent runtime is a supervisory system, not an unrestricted transmitter. Initial operators should include:

- Fabric Manager: inventories chips, board profile, buses, RF chains, antenna paths and capability constraints.
- Survey Planner: creates bounded channel/band schedules and estimates observation coverage.
- Wi-Fi Observer: analyzes passive Wi-Fi metadata, channel occupancy trends and changes over time.
- BLE Observer: summarizes advertisement populations and RSSI distributions while minimizing retained identifiers.
- nRF24 Operator: manages channel sweeps, register health, packet RX/TX test sessions, ACK statistics and peer profiles.
- CC1101 Operator: manages configured sub-GHz profiles, RSSI/packet observations and controlled peer tests.
- Antenna Diagnostics Operator: runs repeatable tiered tests, compares baselines and identifies what cannot be measured with available instrumentation.
- Signal Analyst: computes FFT and time-series features only from actual samples; labels packet-level proxies distinctly from IQ.
- Memory Curator: stores experiment records, calibration notes, radio profiles, findings and provenance.
- Safety Supervisor: validates every action against board capabilities, user authorization, duty/time budgets, frequency/power policy and regional configuration before a TX-capable driver can run.
- Research Synthesizer: turns observations into reproducible experiment notes, hypotheses, and test proposals with confidence and provenance.

Agents may propose actions and compose workflows. They cannot bypass the safety supervisor, directly manipulate undocumented registers without a reviewed driver, or silently change RF settings.

## 6. Virtualized memory and knowledge plane

Use a tiered local-first memory model:
- L0 live state: volatile current measurements, active jobs, queues and short-lived packet buffers.
- L1 session memory: current survey, current test, operator decisions and recent events.
- L2 indexed experiment store: append-only records in LittleFS initially, with schema versioning, bounded retention, checksums and export/import.
- L3 knowledge graph: links among hardware, firmware builds, pins, antenna profiles, radio configurations, experiments, observations, hypotheses and verified findings.
- L4 external archive: optional user-controlled export to a workstation, NAS, or cloud store. Core operation must not require it.

Every record should include schema version, monotonic and wall-clock timestamps where available, board/firmware identity, source subsystem, configuration hash, measurement units, provenance, confidence and whether it is measured, derived, inferred or simulated. Support searchable recall, experiment replay from stored metadata, graph navigation, bookmarks and comparison across firmware builds. Do not persist raw identifiers or packet contents by default when aggregate statistics are sufficient.

## 7. Signal and analytics plane

Separate data types rigorously:
- Raw IQ: timestamped signed I/Q samples with sample rate, center frequency, gain/scale, source and calibration metadata.
- Spectrum: derived FFT bins with window, size, overlap, averaging and units.
- Waterfall: time-indexed spectrum frames.
- Packet telemetry: decoded packet metadata, RSSI/LQI/ACK/error counters.
- Energy detection: boolean or device-specific threshold result such as nRF24 RPD.
- Observation metadata: Wi-Fi/BLE beacon/advertisement metadata.

Candidate analytics include robust baselines, change-point detection, channel occupancy estimates, anomaly scoring, clustering of recurring observations, packet reliability trends, RSSI quantiles, scan-coverage accounting and cross-radio event correlation. Models must report uncertainty and avoid claiming emitter identity, location, protocol decoding, or raw spectrum where the sensor cannot support it.

## 8. Hardware abstraction and discovery

Board profiles must be explicit and versioned. Detect chip model, revision, flash, PSRAM, and available peripherals at runtime. Probe only safe, non-destructive bus/device identity paths. Do not infer GPIO wiring from chip type or connector appearance. For each carrier, store a verified pin map, bus topology, voltage requirements, antenna connector and known conflicts. Unknown wiring remains unknown until user selection or a validated board profile resolves it.

The classic ESP32, ESP32-S3 and ESP32-C3 need separate capability descriptors. A feature is exposed only when the exact target driver is compiled and validated. Native ESP32 sample-dump/IQ work must remain marked experimental until memory ownership, PHY state transitions, capture integrity and restoration are verified on physical hardware.

## 9. Research and extension framework

Maintain a capability matrix against reference projects and upstream libraries, but do not copy code without license and provenance review. Research targets include radio coexistence, ESP-IDF monitor/diagnostic APIs, RF24 capabilities, RadioLib-supported CC1101 modes, embedded DSP, TinyML anomaly detection, local vector/indexed retrieval, graph storage, and secure OTA/firmware provenance.

A feature is complete only when it has:
1. a documented physical capability and limitation;
2. a driver/API and dashboard representation;
3. deterministic tests or a hardware test procedure;
4. measured evidence on the named board;
5. safety and resource constraints;
6. an honest status label: implemented, experimental, simulated, or pending.

## 10. Non-goals and guardrails

Do not build jamming, denial-of-service, unauthorized interception, credential capture, replay/spoofing, or exploit automation. Do not treat undocumented silicon behavior as a hidden feature until validated. The platform can support legitimate protocol research, passive observation, controlled tests with owned peers, diagnostics, education and reproducible discovery without those capabilities.

## 11. Current implementation gaps to close

- Expand nRF24 diagnostics beyond a single boot self-test: read back all relevant registers, verify FIFO/status state, expose pipe/address/data-rate/CRC/retry/PA configuration, RX counters, ACK ratio, packet error counters, channel RPD sweep history and test provenance.
- Add nRF24 controls through validated profiles, not arbitrary unsafe settings; support explicit peer profiles and receive session management.
- Expand ESP32 Wi-Fi/BLE observation telemetry and coexistence scheduling; expose channel/RSSI distributions, scan duration, dropped/partial scan state and shared-chain limitations.
- Implement and hardware-validate native sample capture only where a supported target-specific path exists; do not label placeholder FFT buffers as live spectrum.
- Add CC1101 profile/configuration read-back and test metadata equivalent to nRF24.
- Add common event schema, scheduler, experiment store, memory index and operator framework.
- Add per-chain antenna/link test workflows and a unified system diagnostics report.
- Correct all board-profile documentation and flasher descriptions so pin maps match the compiled image exactly.


## 12. Elastic compute and remote inference

NEXUS must not depend on the ESP32 alone for heavyweight reasoning. Use an elastic, local-first compute model:

- **On-device control plane:** deterministic radio drivers, scheduling, safety policy, telemetry, compact rules, feature extraction, queue management, and immediate fault handling remain local. Radio control must continue safely if the network or model provider disappears.
- **On-device lightweight intelligence:** bounded statistical analytics, threshold adaptation, change-point detection, small classifiers where RAM/PSRAM and latency permit, and retrieval over compact local experiment indexes.
- **Remote inference plane:** when the ESP32 has authorized internet connectivity, it may call a user-configured LLM/API endpoint over authenticated HTTPS for planning, diagnostic interpretation, research synthesis, report generation, and update discovery. The remote model receives curated summaries and explicitly selected evidence, not unrestricted raw packet streams.
- **Task broker:** each agent task declares deadline, estimated memory/compute, privacy class, network requirement, retry policy, and fallback. The broker chooses local deterministic execution, local lightweight inference, or remote LLM inference. If the connection drops, it queues eligible non-urgent work and continues essential local operation.
- **Provider abstraction:** define a small provider interface for endpoint, model identifier, request limits, timeout, token budget, retry/backoff, and structured response validation. Do not hard-code one vendor. Support user-controlled API providers and an optional self-hosted endpoint.
- **Data minimization:** send only the diagnostic bundle needed for the task. Default to aggregate measurements, configuration hashes, firmware identity and error traces. Redact credentials, network passwords, API keys, stable device identifiers and unrelated observations. Require explicit opt-in before uploading packet payloads or detailed identifiers.
- **Secrets:** never embed API keys in public firmware, source code, LittleFS images, manifests, or browser JavaScript. Provision credentials through an authenticated local setup flow; store them in protected NVS where the target supports it, with secure boot/flash-encryption guidance. For deployments where device-side secret protection is insufficient, use a user-controlled relay that holds provider credentials.
- **Budgeting:** enforce per-task token, byte, time and cost budgets; cache repeatable results; deduplicate identical requests; use compact JSON schemas; and require user approval for paid, destructive, or externally visible actions.
- **No model authority over hardware:** LLM output is untrusted advisory input. Validate structured plans against a strict schema and deterministic capability/safety policy. A model cannot directly issue raw SPI writes, arbitrary GPIO changes, undocumented register sequences, or unrestricted RF transmission.

The Wi-Fi station interface is the normal direct internet path on a classic ESP32-WROOM board. The onboard Bluetooth radio is not itself an internet connection; Bluetooth tethering would require a specifically implemented and supported network profile. nRF24 and CC1101 are not general IP uplinks. A phone hotspot, router, or supported external network modem may provide connectivity. Connectivity status must be shown independently from RF observation status.

## 13. Durability, recovery, and lifecycle engineering

Durability is a first-class requirement. The device should recover predictably from brownouts, watchdog resets, network loss, malformed API responses, full storage, radio faults and interrupted updates.

- **Resilient boot:** validate configuration and filesystem metadata, initialize each subsystem independently, and enter a restricted recovery mode if a component repeatedly crashes. One failed radio must not prevent the dashboard or other radios from starting.
- **Watchdogs and supervision:** use task watchdogs, bounded queues, operation deadlines, stack/high-water monitoring, heap/PSRAM watermarks, deadlock detection and a health supervisor. Never let an agent block a real-time radio service.
- **Power integrity:** monitor brownout/reset reasons, avoid high-current radio TX during unstable supply, document antenna/module supply requirements, and expose power-related faults. Hardware power conditioning remains necessary; firmware cannot compensate for inadequate regulators or wiring.
- **Storage endurance:** batch writes, use append-only records with bounded rotation, checksums and schema migrations, avoid writing every RSSI sample to flash, and maintain storage reserve thresholds. Export/backup and restore must be tested.
- **Update safety:** use signed firmware manifests and image verification, HTTPS transport, version/board compatibility checks, staged OTA with rollback where partition layout permits, and a recovery flashing path. Do not install an update solely because an LLM recommends it. Require a trusted release signature and deterministic compatibility checks.
- **Configuration safety:** keep known-good radio profiles, atomic config writes, validation and rollback. A bad pin map or invalid RF profile must not brick normal boot.
- **Network resilience:** bounded exponential backoff with jitter, DNS/TLS failure reporting, request cancellation and no retry storms. The radio observatory remains useful without internet.
- **Observability:** persistent fault codes, reset-cause history, task health, free heap/PSRAM, flash wear/storage use, last successful backup/update, and per-radio error counters. Include exportable support bundles with secrets removed.
- **Physical lifecycle:** strain relief, enclosure/thermal design, antenna connector security, ESD protection, correct module voltage and clean power are part of a durable build, not optional accessories.

A durability acceptance test should include repeated cold boots, forced power interruption during writes and updates, loss/recovery of internet, unavailable model APIs, full storage, one disconnected radio module, and sustained observation sessions. Record reset causes, data integrity, recovery time and resource headroom.

## 14. Implementation sequence for elastic intelligence

1. Implement the local task broker and typed agent job/result schemas before connecting an LLM.
2. Add Wi-Fi station provisioning, connectivity state, DNS/TLS diagnostics and time synchronization without disrupting the device access point.
3. Add one provider-neutral HTTPS inference client with strict timeouts, response-size limits, schema validation, token/cost budgets and secret-safe configuration.
4. Add curated diagnostic bundles and an opt-in remote diagnostic workflow.
5. Add offline task queues, local fallback policies, result caching and experiment-memory retrieval.
6. Add signed release metadata, compatibility checks and rollback-safe OTA after validating the partition scheme on each target.
7. Add long-duration soak and fault-injection tests to the CI/hardware validation plan.

These services are architecture requirements until their code, tests and physical-device validation are complete. Remote inference is an accelerator and advisor, never a dependency for safe radio operation.
