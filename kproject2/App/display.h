#ifndef DISPLAY_H
#define DISPLAY_H

#include "can_bus.h"
#include "door_light.h"

typedef struct {
    can_bus_status_t status;
    uint32_t rx_count;
    uint32_t tx_count;
    uint32_t tx_faults;
    uint16_t rx_id;
    uint8_t rx_dlc;
    uint8_t rx_first;
} display_can_t;

uint16_t display_init(void);
/* Bounded work: at most one 8x16 character is transferred per main-loop call. */
void display_poll(const door_light_t *light, const display_can_t *can,
                  uint32_t now_ms);

#endif
