#include "button_debounce.h"

void button_debounce_init(button_debounce_t *button, bool raw_pressed,
                          uint32_t now_ms)
{
    button->stable = false;
    button->candidate = raw_pressed;
    button->changed_at_ms = now_ms;
}

bool button_debounce_update(button_debounce_t *button, bool raw_pressed,
                            uint32_t now_ms)
{
    if (raw_pressed != button->candidate) {
        button->candidate = raw_pressed;
        button->changed_at_ms = now_ms;
    }

    if (button->stable != button->candidate &&
        (uint32_t)(now_ms - button->changed_at_ms) >= BUTTON_DEBOUNCE_MS) {
        button->stable = button->candidate;
    }

    return button->stable;
}
