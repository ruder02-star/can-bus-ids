#include "can_bus_hal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>

static volatile sig_atomic_t running = 1;

static void handle_sigint(int sig) {
    (void)sig;
    running = 0;
}

static uint8_t compute_xor_checksum(const uint8_t *data, size_t len) {
    uint8_t crc = 0x00;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
    }
    return crc;
}

static void send_ecu_frame(int bus, uint16_t port, uint32_t id,
                           uint16_t val, uint8_t *counter) {
    can_frame_t frame;
    memset(&frame, 0, sizeof(frame));
    frame.can_id = id;
    frame.can_dlc = 8;

    frame.data[0] = (uint8_t)((val >> 8) & 0xFF);
    frame.data[1] = (uint8_t)(val & 0xFF);
    frame.data[6] = (*counter) & 0x0F;
    frame.data[7] = compute_xor_checksum(frame.data, 7);

    can_hal_send(bus, port, &frame);
    *counter = (*counter + 1) & 0x0F;
}

int main(int argc, char *argv[]) {
    uint16_t port = (argc > 1) ? (uint16_t)atoi(argv[1]) : VCAN_DEFAULT_PORT;
    signal(SIGINT, handle_sigint);

    int bus = can_hal_init(false, port);
    if (bus < 0) {
        fprintf(stderr, "[ERROR] Failed to initialize ECU simulator\n");
        return EXIT_FAILURE;
    }

    uint8_t cnt_100 = 0, cnt_200 = 0, cnt_300 = 0;
    uint32_t tick = 0;

    printf("[SIM] Broadcasting legitimate ECU traffic on port %u (Ctrl+C to stop)...\n", port);

    while (running) {
        /* 50 ms task: Wheel Speed ECU (0x200) */
        send_ecu_frame(bus, port, 0x200, (uint16_t)(65 + (tick % 10)), &cnt_200);

        /* 100 ms task: Engine RPM ECU (0x100) */
        if (tick % 2 == 0) {
            send_ecu_frame(bus, port, 0x100, (uint16_t)(2400 + (tick % 200)), &cnt_100);
        }

        /* 200 ms task: ABS Brake ECU (0x300) */
        if (tick % 4 == 0) {
            send_ecu_frame(bus, port, 0x300, 0x0000, &cnt_300);
        }

        tick++;
        can_hal_sleep_ms(50);
    }

    printf("\n[SIM] ECU simulation stopped.\n");
    can_hal_close(bus);
    return EXIT_SUCCESS;
}
