#ifndef BUTTON_DEBOUNCE_H
#define BUTTON_DEBOUNCE_H

#include <stdbool.h>
#include <stdint.h>

#define BUTTON_DEBOUNCE_MS UINT32_C(20)

typedef struct {
    bool stable;
    bool candidate;
    uint32_t changed_at_ms;
} button_debounce_t;

/*
 * Pass a valid object and call init before update. Call serially with samples
 * from one monotonic uint32_t millisecond clock, allowing natural rollover.
 * A candidate must be sampled unchanged for at least 20 ms before acceptance.
 * Even a button held during initialization must pass this debounce interval.
 * GPIO reads, scheduling and any required pull-down belong to the caller.
 */
void button_debounce_init(button_debounce_t *button, bool raw_pressed,
                          uint32_t now_ms);
bool button_debounce_update(button_debounce_t *button, bool raw_pressed,
                            uint32_t now_ms);

#endif
