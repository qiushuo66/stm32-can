#ifndef DOOR_LIGHT_H
#define DOOR_LIGHT_H

#include <stdbool.h>
#include <stdint.h>

#define DOOR_LIGHT_OFF_DELAY_MS UINT32_C(5000)

typedef enum {
    DOOR_LIGHT_MODE_AUTO = 0,
    DOOR_LIGHT_MODE_FORCE_ON,
    DOOR_LIGHT_MODE_FORCE_OFF
} door_light_mode_t;

typedef struct {
    door_light_mode_t mode;
    bool door_open;
    bool lamp_on;
    bool delay_active;
    bool last_pressed;
    bool last_mode_pressed;
    uint32_t closed_at_ms;
} door_light_t;

/*
 * Pass a valid object and initialize it before other operations. Call all
 * interfaces serially with one monotonic uint32_t millisecond clock; pass
 * only declared door_light_mode_t values to set_mode.
 * Natural clock rollover is supported. While a delay is active, service the
 * light before a complete 32-bit clock period has elapsed since closing.
 * GPIO reads, button debouncing and clock acquisition belong to the caller.
 * Update services the old timer, then the door edge, then the mode edge.
 * When both keys rise together, the newly selected mode determines the lamp.
 * Setters first service the timer. Repeating the same door state or mode
 * leaves an unexpired delay unchanged. Setters do not change key history.
 */
void door_light_init(door_light_t *light);
void door_light_tick(door_light_t *light, uint32_t now_ms);
void door_light_set_door(door_light_t *light, bool door_open, uint32_t now_ms);
void door_light_set_mode(door_light_t *light, door_light_mode_t mode,
                         uint32_t now_ms);
void door_light_update(door_light_t *light, bool debounced_door_pressed,
                       bool debounced_mode_pressed,
                       uint32_t now_ms);

#endif
