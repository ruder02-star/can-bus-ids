# Real-Time CAN Bus Intrusion Detection System (Cross-Platform C)

A lightweight, rule-based **Controller Area Network (CAN) Intrusion Detection System** written in Embedded C with a cross-platform Hardware Abstraction Layer (`can_bus_hal`). Emulates a multi-ECU automotive CAN bus over local loopback UDP (`127.0.0.1:11898`) so it compiles and runs natively on **Windows**, **macOS**, and **Linux** with zero external dependencies.

## Detection Capabilities

| Attack Vector | Detection Mechanism | Monitored Parameter |
| :--- | :--- | :--- |
| **Arbitration ID Spoofing** | Strict ECU Whitelisting | Standard 11-bit CAN ID (`0x100`, `0x200`, `0x300`) |
| **DoS / Message Flooding** | Inter-Arrival Time ($\Delta t$) Analysis | High-res monotonic timer against minimum ECU period |
| **Replay Attack** | AUTOSAR-Style Alive Counter | 4-bit rolling sequence counter (`data[6] & 0x0F`) |
| **Payload Tampering** | Frame Integrity Verification | DLC length (`8` bytes) & XOR checksum (`data[7]`) |

## Quick Start

### Option A: Windows (MinGW / GCC)
1. **Compile all three binaries:**
   ```powershell
   gcc -Wall -Wextra -O2 -std=c11 src/ids_engine.c src/can_bus_hal.c -o ids_engine.exe -lws2_32
   gcc -Wall -Wextra -O2 -std=c11 src/ecu_simulator.c src/can_bus_hal.c -o ecu_simulator.exe -lws2_32
   gcc -Wall -Wextra -O2 -std=c11 src/attack_simulator.c src/can_bus_hal.c -o attack_simulator.exe -lws2_32
   ```
2. **Run in three terminals:**
   * **Terminal 1 (Start IDS):** `.\ids_engine.exe`
   * **Terminal 2 (Start Normal ECUs):** `.\ecu_simulator.exe`
   * **Terminal 3 (Launch Attacks):** `.\attack_simulator.exe`

### Option B: macOS / Linux
1. **Compile:**
   ```bash
   make
   ```
2. **Run in three terminals:**
   * **Terminal 1 (Start IDS):** `./ids_engine`
   * **Terminal 2 (Start Normal ECUs):** `./ecu_simulator`
   * **Terminal 3 (Launch Attacks):** `./attack_simulator`

## Sample IDS Detection Output

```text
[IDS] Listening on Virtual CAN Bus (127.0.0.1:11898)
[IDS] Whitelisted ECUs: 0x100, 0x200, 0x300
[IDS] Press Ctrl+C to stop and print telemetry summary.

[ALERT][SPOOFED_ID] Unauthorized ID 0x666 | DLC=8
[ALERT][REPLAY_ATTACK] Engine_RPM_ECU (0x100) counter=1 (expected 9)
[ALERT][FREQ_ANOMALY] Wheel_Speed_ECU (0x200) dt=5.04 ms (min 22.0 ms)

=== CAN IDS Session Summary ===
Total Frames Inspected : 142
Spoofed ID Alerts      : 1
Frequency Alerts       : 14
Replay/Integrity Alerts: 1
```
