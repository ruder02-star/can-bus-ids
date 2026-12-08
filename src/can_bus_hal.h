#ifndef CAN_BUS_HAL_H
#define CAN_BUS_HAL_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define VCAN_DEFAULT_PORT 11898
#define CAN_MAX_DLEN      8
#define CAN_SFF_MASK      0x000007FFU

typedef struct {
    uint32_t can_id;
    uint8_t  can_dlc;
    uint8_t  data[CAN_MAX_DLEN];
} can_frame_t;

int    can_hal_init(bool is_listener, uint16_t port);
int    can_hal_send(int handle, uint16_t port, const can_frame_t *frame);
int    can_hal_recv(int handle, can_frame_t *frame, int timeout_ms);
void   can_hal_close(int handle);
double can_hal_now_ms(void);
void   can_hal_sleep_ms(uint32_t ms);

#endif /* CAN_BUS_HAL_H */
