#include "door_light.h"

void door_light_init(door_light_t *light)
{
    light->mode = DOOR_LIGHT_MODE_AUTO;
    light->door_open = false;
    light->lamp_on = false;
    light->delay_active = false;
    light->last_pressed = false;
    light->last_mode_pressed = false;
    light->closed_at_ms = UINT32_C(0);
}

void door_light_tick(door_light_t *light, uint32_t now_ms)
{
    if (light->delay_active &&
        (uint32_t)(now_ms - light->closed_at_ms) >=
            DOOR_LIGHT_OFF_DELAY_MS) {
        light->lamp_on = false;
        light->delay_active = false;
    }
}

void door_light_set_door(door_light_t *light, bool door_open, uint32_t now_ms)
{
    door_light_tick(light, now_ms);

    /* Repeated CLOSE reports must not restart an existing delay. */
    if (door_open == light->door_open) {
        return;
    }

    /* Forced modes remember the door without changing their lamp output. */
    light->door_open = door_open;
    if (light->mode != DOOR_LIGHT_MODE_AUTO) {
        return;
    }

    light->lamp_on = true;
    if (door_open) {
        /* Reopening wins even when the old delay expires now. */
        light->delay_active = false;
    } else {
        light->closed_at_ms = now_ms;
        light->delay_active = true;
    }
}

void door_light_set_mode(door_light_t *light, door_light_mode_t mode,
                         uint32_t now_ms)
{
    door_light_tick(light, now_ms);

    /* Repeated MODE AUTO must not cancel a normal closing delay. */
    if (mode == light->mode) {
        return;
    }

    /* Returning to auto judges the door now, without restoring a delay. */
    light->mode = mode;
    light->delay_active = false;
    light->lamp_on = (mode == DOOR_LIGHT_MODE_FORCE_ON) ||
                     (mode == DOOR_LIGHT_MODE_AUTO && light->door_open);
}

void door_light_update(door_light_t *light, bool debounced_door_pressed,
                       bool debounced_mode_pressed,
                       uint32_t now_ms)
{
    door_light_mode_t next_mode = light->mode;

    /* Service time on every call, including while either button is held. */
    door_light_tick(light, now_ms);

    /* Process the door first; a simultaneous mode edge sets the final output. */
    if (debounced_door_pressed && !light->last_pressed) {
        door_light_set_door(light, !light->door_open, now_ms);
    }

    if (debounced_mode_pressed && !light->last_mode_pressed) {
        switch (light->mode) {
        case DOOR_LIGHT_MODE_AUTO:
            next_mode = DOOR_LIGHT_MODE_FORCE_ON;
            break;
        case DOOR_LIGHT_MODE_FORCE_ON:
            next_mode = DOOR_LIGHT_MODE_FORCE_OFF;
            break;
        case DOOR_LIGHT_MODE_FORCE_OFF:
            next_mode = DOOR_LIGHT_MODE_AUTO;
            break;
        }
        door_light_set_mode(light, next_mode, now_ms);
    }

    /* Separate histories make held keys independent and trigger only once. */
    light->last_pressed = debounced_door_pressed;
    light->last_mode_pressed = debounced_mode_pressed;
}
