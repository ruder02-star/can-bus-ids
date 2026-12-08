#include "can_bus_hal.h"
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>

#define NUM_KNOWN_ECUS 3

typedef struct {
    uint32_t id;
    const char *name;
    double expected_period_ms;
    double min_allowed_ms;
    bool initialized;
    double last_seen_ms;
    uint8_t last_counter;
} ecu_profile_t;

static volatile sig_atomic_t keep_running = 1;

static void handle_sigint(int sig) {
    (void)sig;
    keep_running = 0;
}

static uint8_t compute_xor_checksum(const uint8_t *data, size_t len) {
    uint8_t crc = 0x00;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
    }
    return crc;
}

static ecu_profile_t* find_ecu(ecu_profile_t *ecus, size_t count, uint32_t id) {
    for (size_t i = 0; i < count; i++) {
        if (ecus[i].id == id) {
            return &ecus[i];
        }
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    uint16_t port = (argc > 1) ? (uint16_t)atoi(argv[1]) : VCAN_DEFAULT_PORT;
    signal(SIGINT, handle_sigint);

    ecu_profile_t known_ecus[NUM_KNOWN_ECUS] = {
        {0x100, "Engine_RPM_ECU",  100.0, 45.0, false, 0.0, 0},
        {0x200, "Wheel_Speed_ECU",  50.0, 22.0, false, 0.0, 0},
        {0x300, "ABS_Brake_ECU",   200.0, 90.0, false, 0.0, 0}
    };

    int bus = can_hal_init(true, port);
    if (bus < 0) {
        fprintf(stderr, "[ERROR] Failed to bind virtual CAN bus on port %u\n", port);
        return EXIT_FAILURE;
    }

    unsigned long total_frames = 0;
    unsigned long spoof_alerts = 0;
    unsigned long freq_alerts = 0;
    unsigned long replay_alerts = 0;

    printf("[IDS] Listening on Virtual CAN Bus (127.0.0.1:%u)\n", port);
    printf("[IDS] Whitelisted ECUs: 0x100, 0x200, 0x300\n");
    printf("[IDS] Press Ctrl+C to stop and print telemetry summary.\n\n");

    can_frame_t frame;
    while (keep_running) {
        int status = can_hal_recv(bus, &frame, 250);
        if (status <= 0) {
            continue;
        }

        double now_ms = can_hal_now_ms();
        total_frames++;

        uint32_t id = frame.can_id & CAN_SFF_MASK;
        ecu_profile_t *ecu = find_ecu(known_ecus, NUM_KNOWN_ECUS, id);

        /* Detection 1: Unauthorized Arbitration ID (Spoofing) */
        if (ecu == NULL) {
            spoof_alerts++;
            printf("[ALERT][SPOOFED_ID] Unauthorized ID 0x%03X | DLC=%u\n",
                   id, frame.can_dlc);
            continue;
        }

        /* Detection 2: Payload Length & XOR Checksum Integrity */
        if (frame.can_dlc != 8 ||
            compute_xor_checksum(frame.data, 7) != frame.data[7]) {
            replay_alerts++;
            printf("[ALERT][INTEGRITY_FAIL] %s (0x%03X) invalid DLC or checksum\n",
                   ecu->name, id);
            continue;
        }

        uint8_t rx_counter = frame.data[6] & 0x0F;

        if (!ecu->initialized) {
            ecu->initialized = true;
            ecu->last_seen_ms = now_ms;
            ecu->last_counter = rx_counter;
            continue;
        }

        double dt_ms = now_ms - ecu->last_seen_ms;
        uint8_t expected_counter = (ecu->last_counter + 1) & 0x0F;

        /* Detection 3: Inter-Arrival Frequency Anomaly (DoS / Injection) */
        if (dt_ms < ecu->min_allowed_ms) {
            freq_alerts++;
            printf("[ALERT][FREQ_ANOMALY] %s (0x%03X) dt=%.2f ms (min %.1f ms)\n",
                   ecu->name, id, dt_ms, ecu->min_allowed_ms);
        }

        /* Detection 4: Rolling Alive-Counter Mismatch (Replay Attack) */
        if (rx_counter != expected_counter) {
            replay_alerts++;
            printf("[ALERT][REPLAY_ATTACK] %s (0x%03X) counter=%u (expected %u)\n",
                   ecu->name, id, rx_counter, expected_counter);
        }

        ecu->last_seen_ms = now_ms;
        ecu->last_counter = rx_counter;
    }

    printf("\n=== CAN IDS Session Summary ===\n");
    printf("Total Frames Inspected : %lu\n", total_frames);
    printf("Spoofed ID Alerts      : %lu\n", spoof_alerts);
    printf("Frequency Alerts       : %lu\n", freq_alerts);
    printf("Replay/Integrity Alerts: %lu\n", replay_alerts);

    can_hal_close(bus);
    return EXIT_SUCCESS;
}
