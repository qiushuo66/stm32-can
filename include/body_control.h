#ifndef BODY_CONTROL_H
#define BODY_CONTROL_H

#include <stdbool.h>
#include <stdint.h>

#define BODY_CONTROL_OFF_DELAY_MS UINT32_C(3000)

typedef enum {
    BODY_MODE_AUTO = 0,
    BODY_MODE_FORCE_ON,
    BODY_MODE_FORCE_OFF
} body_mode_t;

typedef struct {
    body_mode_t mode;
    bool door_open;
    bool lamp_on;
    bool delay_active;
    uint32_t close_started_ms;
} body_control_t;

/*
 * Caller contract:
 * - Pass a valid pointer; call init before any other operation.
 * - Read fields for observation only; use these functions to change state.
 * - Serialize calls in one execution context (no concurrent ISR/task access).
 * - Supply milliseconds from one monotonic uint32_t clock, modulo 2^32.
 * - While a delay is active, service the controller before a full clock wrap
 *   has elapsed since closing. A backwards clock jump is unsupported.
 *
 * Door and mode events process elapsed time before applying the event.
 * GPIO polarity, key debouncing, clock acquisition, and scheduling belong
 * to the caller. A tick never waits; it only evaluates the supplied time.
 */
void body_control_init(body_control_t *control);
void body_control_tick(body_control_t *control, uint32_t now_ms);
void body_control_set_door(body_control_t *control, bool door_open,
                           uint32_t now_ms);
void body_control_toggle_door(body_control_t *control, uint32_t now_ms);
void body_control_next_mode(body_control_t *control, uint32_t now_ms);

#endif
