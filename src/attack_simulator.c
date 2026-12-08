#include "can_bus_hal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t compute_xor_checksum(const uint8_t *data, size_t len) {
    uint8_t crc = 0x00;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
    }
    return crc;
}

int main(int argc, char *argv[]) {
    uint16_t port = (argc > 1) ? (uint16_t)atoi(argv[1]) : VCAN_DEFAULT_PORT;

    int bus = can_hal_init(false, port);
    if (bus < 0) {
        fprintf(stderr, "[ERROR] Failed to initialize attack simulator\n");
        return EXIT_FAILURE;
    }

    /* Attack 1: Spoofed Arbitration ID (0x666) */
    printf("=== [1/3] Injecting Spoofed Arbitration ID (0x666) ===\n");
    can_frame_t spoof = {
        .can_id = 0x666,
        .can_dlc = 8,
        .data = {0xDE, 0xAD, 0xBE, 0xEF, 0xCA, 0xFE, 0xBA, 0xBE}
    };
    can_hal_send(bus, port, &spoof);
    can_hal_sleep_ms(1000);

    /* Attack 2: Replay Attack on Engine RPM (0x100) with stale counter */
    printf("=== [2/3] Injecting Replay Frame on Engine RPM (0x100) ===\n");
    can_frame_t replay;
    memset(&replay, 0, sizeof(replay));
    replay.can_id = 0x100;
    replay.can_dlc = 8;
    replay.data[0] = 0x09;
    replay.data[1] = 0x60;
    replay.data[6] = 0x01; /* Frozen stale alive counter */
    replay.data[7] = compute_xor_checksum(replay.data, 7);
    can_hal_send(bus, port, &replay);
    can_hal_sleep_ms(1000);

    /* Attack 3: High-Frequency DoS Flood on Wheel Speed (0x200) */
    printf("=== [3/3] Injecting High-Frequency DoS Flood on Wheel Speed (0x200) ===\n");
    for (uint8_t i = 0; i < 15; i++) {
        can_frame_t flood;
        memset(&flood, 0, sizeof(flood));
        flood.can_id = 0x200;
        flood.can_dlc = 8;
        flood.data[1] = 0x41;
        flood.data[6] = i & 0x0F;
        flood.data[7] = compute_xor_checksum(flood.data, 7);
        can_hal_send(bus, port, &flood);
        can_hal_sleep_ms(5); /* 5 ms burst violates 22 ms minimum period */
    }

    printf("=== Attack Simulation Complete ===\n");
    can_hal_close(bus);
    return EXIT_SUCCESS;
}
