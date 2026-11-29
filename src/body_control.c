#include "body_control.h"

void body_control_init(body_control_t *control)
{
    control->mode = BODY_MODE_AUTO;
    control->door_open = false;
    control->lamp_on = false;
    control->delay_active = false;
    control->close_started_ms = UINT32_C(0);
}

void body_control_tick(body_control_t *control, uint32_t now_ms)
{
    /* Unsigned elapsed time also works across one uint32_t clock rollover. */
    if (control->delay_active &&
        (uint32_t)(now_ms - control->close_started_ms) >=
            BODY_CONTROL_OFF_DELAY_MS) {
        control->delay_active = false;
        control->lamp_on = false;
    }
}

void body_control_set_door(body_control_t *control, bool door_open,
                           uint32_t now_ms)
{
    body_control_tick(control, now_ms);

    /* Only an actual open-to-closed edge starts the delay. */
    if (control->door_open == door_open) {
        return;
    }

    control->door_open = door_open;
    if (control->mode != BODY_MODE_AUTO) {
        return;
    }

    if (door_open) {
        control->delay_active = false;
        control->lamp_on = true;
    } else {
        control->close_started_ms = now_ms;
        control->delay_active = true;
        control->lamp_on = true;
    }
}

void body_control_toggle_door(body_control_t *control, uint32_t now_ms)
{
    body_control_set_door(control, !control->door_open, now_ms);
}

void body_control_next_mode(body_control_t *control, uint32_t now_ms)
{
    body_control_tick(control, now_ms);
    control->delay_active = false;

    switch (control->mode) {
    case BODY_MODE_AUTO:
        control->mode = BODY_MODE_FORCE_ON;
        break;
    case BODY_MODE_FORCE_ON:
        control->mode = BODY_MODE_FORCE_OFF;
        break;
    case BODY_MODE_FORCE_OFF:
        control->mode = BODY_MODE_AUTO;
        break;
    }

    control->lamp_on = (control->mode == BODY_MODE_FORCE_ON) ||
                       (control->mode == BODY_MODE_AUTO && control->door_open);
}
